//
//  XTreArchive.cpp
//  libRealSpace
//
//  Archive XTRE de Wings of Glory (strike_commander_re/analysis/wings/README.md § 7.2 et § 7.3).
//

#include "XTreArchive.h"
#include <cctype>
#include <cstdio>
#include <cstring>

static const uint32_t XTRE_EMPTY = 0xFFFFFFFF;
static const uint32_t XTRE_NOT_FOUND = 0;
static const uint32_t XTRE_SIZE_MASK = 0x3FFFFFFF;

XTreArchive::XTreArchive() {
    this->path[0] = '\0';
}

// L'archive garde les entrées qu'elle a rendues et les données qu'elle a décompressées, et les libère.
XTreArchive::~XTreArchive() {
    for (auto &item : this->loaded) {
        delete item.second;
    }
    for (uint8_t *buffer : this->buffers) {
        delete[] buffer;
    }
}

bool XTreArchive::IsXtre(const uint8_t *data, size_t size) {
    return data != nullptr && size >= 24 && memcmp(data, "XTRE", 4) == 0;
}

uint32_t XTreArchive::Hash(const char *name) {
    uint32_t h = 0;
    for (const unsigned char *p = (const unsigned char *)name; *p != 0; p++) {
        h = (h << 3) | (h >> 29);
        h = h + (uint32_t)toupper(*p);
    }
    return h;
}

uint32_t XTreArchive::ReadU32(size_t offset) {
    if (offset + 4 > this->size) {
        return 0;
    }
    return (uint32_t)this->data[offset] | ((uint32_t)this->data[offset + 1] << 8) |
           ((uint32_t)this->data[offset + 2] << 16) | ((uint32_t)this->data[offset + 3] << 24);
}

// En-tête : le jeu exige 'XTRE' puis 0 (GLORY.EXE, 914DCh).
bool XTreArchive::InitFromRAM(const char *name, uint8_t *data, size_t size) {
    strncpy(this->path, name, sizeof(this->path) - 1);
    this->path[sizeof(this->path) - 1] = '\0';
    this->data = data;
    this->size = size;
    this->valid = false;
    if (!IsXtre(data, size) || this->ReadU32(4) != 0) {
        printf("'%s' n'est pas une archive XTRE.\n", name);
        return false;
    }
    this->hash_start = this->ReadU32(8);
    this->hash_end = this->ReadU32(12);
    this->files_start = this->ReadU32(16);
    this->data_start = this->ReadU32(20);
    if (this->hash_start > this->hash_end || this->hash_end > this->files_start ||
        this->files_start > this->data_start || this->data_start > size) {
        printf("'%s' : en-tête XTRE incohérent.\n", name);
        return false;
    }
    this->valid = true;
    return true;
}

size_t XTreArchive::GetNumFiles(void) {
    return (this->data_start - this->files_start) / 8;
}

std::vector<uint32_t> XTreArchive::GetHashes(void) {
    std::vector<uint32_t> hashes;
    for (uint32_t slot = this->hash_start; slot + 8 <= this->hash_end; slot += 8) {
        if (this->ReadU32(slot + 4) != XTRE_EMPTY) {
            hashes.push_back(this->ReadU32(slot));
        }
    }
    return hashes;
}

// Recherche du jeu (GLORY.EXE, 91B9Eh) : arbre binaire rangé dans un tableau de cases de 8 octets (hachage, position
// de l'enregistrement du fichier). On part de la case 1 ; hachage égal : trouvé ; plus petit (comparaison sans
// signe) : case 2i ; plus grand : case 2i + 1 ; arrêt à la fin de l'index ou sur une case vide.
uint32_t XTreArchive::FindRecord(uint32_t hash) {
    size_t slots = (this->hash_end - this->hash_start) / 8;
    size_t i = 1;
    while (i <= slots) {
        size_t offset = this->hash_start + (i - 1) * 8;
        uint32_t record = this->ReadU32(offset + 4);
        if (record == XTRE_EMPTY) {
            return XTRE_NOT_FOUND;
        }
        uint32_t slotHash = this->ReadU32(offset);
        if (hash == slotHash) {
            return record;
        }
        if (hash < slotHash) {
            i = 2 * i;
        } else {
            i = 2 * i + 1;
        }
    }
    return XTRE_NOT_FOUND;
}

// Enregistrement de 8 octets de la table des fichiers (GLORY.EXE, 918E6h) : position du fichier, puis taille
// décompressée sur les 30 bits bas et mode de stockage dans les bits 31 et 30. Longueur stockée : position suivante
// moins celle-ci (fin de l'archive pour le dernier fichier).
TreEntry *XTreArchive::ReadRecord(uint32_t record, const std::string &name) {
    auto found = this->loaded.find(record);
    if (found != this->loaded.end()) {
        return found->second;
    }
    if (record < this->files_start || record + 8 > this->data_start) {
        printf("XTRE '%s' : enregistrement %u hors de la table des fichiers, %s non lu.\n", this->path, record,
               name.c_str());
        return nullptr;
    }
    uint32_t position = this->ReadU32(record);
    uint32_t word = this->ReadU32(record + 4);
    uint32_t end = (uint32_t)this->size;
    if (record + 16 <= this->data_start) {
        end = this->ReadU32(record + 8);
    }
    if (position > end || end > this->size) {
        printf("XTRE '%s' : position du fichier %s incohérente.\n", this->path, name.c_str());
        return nullptr;
    }
    size_t stored = end - position;
    size_t unpacked = word & XTRE_SIZE_MASK;
    int mode = (int)(word >> 30);
    TreEntry *entry = new TreEntry();
    entry->unknownFlag = (uint8_t)mode;
    strncpy(entry->name, name.c_str(), sizeof(entry->name) - 1);
    entry->name[sizeof(entry->name) - 1] = '\0';
    if (mode == 0) {
        entry->data = this->data + position;
        entry->size = stored;
    } else {
        uint8_t *buffer = new uint8_t[unpacked > 0 ? unpacked : 1];
        bool ok = false;
        if (mode == 2) {
            ok = DecodeLZW(this->data + position, stored, buffer, unpacked);
        } else if (mode == 3) {
            ok = DecodeLZ(this->data + position, stored, buffer, unpacked);
        }
        if (!ok) {
            printf("XTRE '%s' : %s, mode %d, décompression incomplète.\n", this->path, name.c_str(), mode);
        }
        this->buffers.push_back(buffer);
        entry->data = buffer;
        entry->size = unpacked;
    }
    this->loaded[record] = entry;
    return entry;
}

// Une case de l'index dont la position est avant la table des fichiers désigne une liste de collisions : plusieurs
// noms de même hachage, chacun écrit en clair (octet longueur, nom, u32 position de l'enregistrement du fichier), à la
// suite. FLIGHTCD.TRE en a 5, de 2 noms chacune (MISN-18 à MISN-21, MISN-28 à MISN-31, MISN-38 et MISN-40). Le nombre
// de noms d'une liste n'est pas écrit : la lecture s'arrête au premier nom d'un autre hachage, ou à la table des
// fichiers (règle tirée des données ; la lecture de cette liste dans GLORY.EXE n'a pas été relue).
uint32_t XTreArchive::FindInCollisionList(uint32_t list, uint32_t hash, const std::string &upperName) {
    size_t offset = list;
    while (offset < this->files_start) {
        size_t length = this->data[offset];
        if (length == 0 || offset + 1 + length + 4 > this->files_start) {
            break;
        }
        std::string name((const char *)this->data + offset + 1, length);
        for (char &c : name) {
            c = (char)toupper((unsigned char)c);
        }
        if (Hash(name.c_str()) != hash) {
            break;
        }
        if (name == upperName) {
            return this->ReadU32(offset + 1 + length);
        }
        offset += 1 + length + 4;
    }
    return XTRE_NOT_FOUND;
}

TreEntry *XTreArchive::GetEntryByName(const char *entryName) {
    if (!this->valid || entryName == nullptr) {
        return nullptr;
    }
    std::string upper = entryName;
    for (char &c : upper) {
        c = (char)toupper((unsigned char)c);
    }
    uint32_t hash = Hash(upper.c_str());
    uint32_t record = this->FindRecord(hash);
    if (record == XTRE_NOT_FOUND) {
        return nullptr;
    }
    if (record < this->files_start) {
        record = this->FindInCollisionList(record, hash, upper);
        if (record == XTRE_NOT_FOUND) {
            return nullptr;
        }
    }
    return this->ReadRecord(record, upper);
}

bool XTreArchive::IsCollision(uint32_t hash) {
    uint32_t record = this->FindRecord(hash);
    return record != XTRE_NOT_FOUND && record < this->files_start;
}

TreEntry *XTreArchive::GetEntryByHash(uint32_t hash) {
    if (!this->valid) {
        return nullptr;
    }
    uint32_t record = this->FindRecord(hash);
    if (record == XTRE_NOT_FOUND || record < this->files_start) {
        return nullptr;
    }
    char name[16];
    snprintf(name, sizeof(name), "#%08X", hash);
    return this->ReadRecord(record, name);
}

void XTreArchive::List(FILE *output) {
    fprintf(output, "Archive XTRE '%s' : %zu fichiers, %zu hachages.\n", this->path, this->GetNumFiles(),
            this->GetHashes().size());
}

// Mode 2 (GLORY.EXE, 93046h) : codes de 9 à 12 bits lus du bit bas au bit haut, 256 = remise à zéro (retour à 9
// bits), 257 = fin, premier code libre 258.
bool XTreArchive::DecodeLZW(const uint8_t *src, size_t srcSize, uint8_t *dst, size_t size) {
    const int clearCode = 256;
    const int endCode = 257;
    const int firstFree = 258;
    const int maxCodes = 4096;
    std::vector<int> prefix(maxCodes, -1);
    std::vector<uint8_t> suffix(maxCodes, 0);
    std::vector<uint8_t> stack;
    for (int i = 0; i < 256; i++) {
        suffix[i] = (uint8_t)i;
    }
    int bits = 9;
    int limit = 512;
    int next = firstFree;
    int previous = -1;
    uint8_t firstByte = 0;
    size_t written = 0;
    size_t bitPosition = 0;
    size_t totalBits = srcSize * 8;
    while (written < size && bitPosition + bits <= totalBits) {
        size_t byte = bitPosition >> 3;
        uint32_t value = src[byte];
        if (byte + 1 < srcSize) {
            value |= (uint32_t)src[byte + 1] << 8;
        }
        if (byte + 2 < srcSize) {
            value |= (uint32_t)src[byte + 2] << 16;
        }
        int code = (int)((value >> (bitPosition & 7)) & ((1u << bits) - 1));
        bitPosition += bits;
        if (code == endCode) {
            break;
        }
        if (code == clearCode) {
            bits = 9;
            limit = 512;
            next = firstFree;
            previous = -1;
            continue;
        }
        int current = code;
        stack.clear();
        if (code >= next) {
            if (code != next || previous < 0) {
                return false;
            }
            stack.push_back(firstByte);
            current = previous;
        }
        while (current >= 256) {
            stack.push_back(suffix[current]);
            current = prefix[current];
        }
        stack.push_back((uint8_t)current);
        firstByte = (uint8_t)current;
        while (!stack.empty() && written < size) {
            dst[written] = stack.back();
            written++;
            stack.pop_back();
        }
        if (previous >= 0 && next < maxCodes) {
            prefix[next] = previous;
            suffix[next] = firstByte;
            next++;
            if (next >= limit && bits < 12) {
                bits++;
                limit <<= 1;
            }
        }
        previous = code;
    }
    return written == size;
}

// Mode 3 (GLORY.EXE, 932FCh), octet de tête b0 ; les octets « copiés » viennent du flux, la « copie » de ce qui est
// déjà décodé :
//   0xxxxxxx b1           : b0 & 3 octets copiés, puis ((b0 & 1Ch) >> 2) + 3 octets depuis ((b0 & 60h) << 3) + b1 + 1
//                           octets en arrière ;
//   10xxxxxx b1 b2        : b1 >> 6 octets copiés, puis (b0 & 3Fh) + 4 octets depuis ((b1 & 3Fh) << 8) + b2 + 1 ;
//   110xxxxx b1 b2 b3     : b0 & 3 octets copiés, puis ((b0 & 0Ch) << 6) + b3 + 5 octets depuis
//                           ((b0 & 10h) << 12) + (b1 << 8) + b2 + 1 ;
//   111xxxxx              : ((b0 & 1Fh) << 2) + 4 octets copiés ; si ce nombre dépasse 112 : b0 & 3 octets copiés,
//                           puis fin.
bool XTreArchive::DecodeLZ(const uint8_t *src, size_t srcSize, uint8_t *dst, size_t size) {
    size_t in = 0;
    size_t out = 0;
    while (in < srcSize && out < size) {
        uint8_t b0 = src[in];
        size_t literal = 0;
        size_t count = 0;
        size_t distance = 0;
        if ((b0 & 0x80) == 0) {
            if (in + 2 > srcSize) {
                return false;
            }
            uint8_t b1 = src[in + 1];
            in += 2;
            literal = b0 & 3;
            count = ((b0 & 0x1C) >> 2) + 3;
            distance = ((size_t)(b0 & 0x60) << 3) + b1 + 1;
        } else if ((b0 & 0x40) == 0) {
            if (in + 3 > srcSize) {
                return false;
            }
            uint8_t b1 = src[in + 1];
            uint8_t b2 = src[in + 2];
            in += 3;
            literal = b1 >> 6;
            count = (b0 & 0x3F) + 4;
            distance = ((size_t)(b1 & 0x3F) << 8) + b2 + 1;
        } else if ((b0 & 0x20) == 0) {
            if (in + 4 > srcSize) {
                return false;
            }
            uint8_t b1 = src[in + 1];
            uint8_t b2 = src[in + 2];
            uint8_t b3 = src[in + 3];
            in += 4;
            literal = b0 & 3;
            count = ((size_t)(b0 & 0x0C) << 6) + b3 + 5;
            distance = ((size_t)(b0 & 0x10) << 12) + ((size_t)b1 << 8) + b2 + 1;
        } else {
            in += 1;
            literal = ((size_t)(b0 & 0x1F) << 2) + 4;
            bool last = false;
            if (literal > 0x70) {
                literal = b0 & 3;
                last = true;
            }
            if (in + literal > srcSize || out + literal > size) {
                return false;
            }
            memcpy(dst + out, src + in, literal);
            in += literal;
            out += literal;
            if (last) {
                break;
            }
            continue;
        }
        if (in + literal > srcSize || out + literal > size) {
            return false;
        }
        memcpy(dst + out, src + in, literal);
        in += literal;
        out += literal;
        if (distance > out || out + count > size) {
            return false;
        }
        // Copie octet par octet : la source peut chevaucher ce qui est écrit.
        for (size_t k = 0; k < count; k++) {
            dst[out] = dst[out - distance];
            out++;
        }
    }
    return out == size;
}
