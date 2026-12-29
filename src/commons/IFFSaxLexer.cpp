#include "IFFSaxLexer.h"
#include <cstring>
#include <string>

#include "../realspace/Base.h"
IFFSaxLexer::IFFSaxLexer() {
    this->stream = NULL;
    this->data = NULL;
    this->size = 0;
    this->path[0] = '\0';
}

IFFSaxLexer::~IFFSaxLexer() {}
bool IFFSaxLexer::InitFromFile(const char *filepath,
                               std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> events) {
    char fullPath[512];
    fullPath[0] = '\0';

    // Check if filepath contains directory separators
    if (strchr(filepath, '/') != NULL || strchr(filepath, '\\') != NULL) {
        strcat(fullPath, filepath);
    } else {
        strcat(fullPath, GetBase());
        strcat(fullPath, filepath);
    }
    
    FILE *file = fopen(fullPath, "r+b");
    printf("IFF SAX:opening %s\n", fullPath);

    if (!file) {
        printf("IFF SAX:Unable to open IFF archive: '%s'.\n", filepath);
        return false;
    }

    fseek(file, 0, SEEK_END);
    size_t fileSize = ftell(file);
    fseek(file, 0, SEEK_SET);

    uint8_t *fileData = new uint8_t[fileSize];
    size_t t = fread(fileData, 1, fileSize, file);
    printf("file %s read %zu bytes should be %zu\n", fullPath, t, fileSize);
    strcpy(this->path, filepath);
    fclose(file);
    bool loaded = InitFromRAM(fileData, fileSize, events);
    delete[] fileData;
    return loaded;
}

bool IFFSaxLexer::InitFromRAM(
    uint8_t *data,
    size_t size,
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> events
) {
    this->data = data;
    this->size = size;
    this->stream = new ByteStream();
    this->stream->Set(this->data, size);
    Parse(events);
    delete this->stream;
    this->stream = nullptr;
    if (this->data != data) {
        delete[] this->data;
    }
    this->data = nullptr;
    return true;
}

void IFFSaxLexer::Parse(std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> events) {
    size_t read = 0;
    while (read < this->size) {
        std::vector<uint8_t> bname = this->stream->ReadBytes(4);
        read += 4;
        if (read >= this->size) {
            break;
        };
        std::string chunk_stype;
        chunk_stype.assign(bname.begin(), bname.end());

        if (chunk_stype == "FORM") {
            size_t chunk_size = this->stream->ReadUInt32BE();
            if (chunk_size % 2 != 0) {
                chunk_size++;
            }
            if ((chunk_size + 8 > this->size) && (read == 4)) {
                uint8_t *fixed_data = new uint8_t[chunk_size + 8];
                memset(fixed_data, 0, chunk_size + 8);
                memcpy(fixed_data, this->data, this->size);
                //uint8_t *dt = this->data;
                size_t currentPos = this->stream->GetCurrentPosition(); 
                this->data = fixed_data;
                this->size = chunk_size + 8;
                delete this->stream;
                this->stream = new ByteStream();
                this->stream->Set(this->data, this->size);
                this->stream->MoveForward(currentPos);
            }
            std::vector<uint8_t> bname = this->stream->ReadBytes(4);
            chunk_stype.assign(bname.begin(), bname.end());
            size_t children_start = this->stream->GetCurrentPosition();
            size_t children_end = this->childrenEnd(children_start, chunk_size + size_offset);
            if (children_end > chunk_size + size_offset && this->safeChunkEnd(children_start + children_end)) {
                printf("IFF SAX: FORM %s annonce %zu octets, ses chunks en occupent %zu, taille corrigee\n", chunk_stype.c_str(), chunk_size, children_end - size_offset);
                chunk_size = children_end - size_offset;
            }
            
            read += 8;
            if (events.count(chunk_stype) > 0) {
                if (chunk_size + size_offset > this->stream->GetSize() - this->stream->GetCurrentPosition()) {
                    printf("IFF SAX: chunk %s annonce %zu octets, il en reste %zu (conteneur %.4s de %zu octets, fichier '%s')\n", chunk_stype.c_str(), (size_t)(chunk_size + size_offset), this->stream->GetSize() - this->stream->GetCurrentPosition(), (const char *)this->data, this->size, this->path);
                }
                uint8_t * chunk_data = (uint8_t *)calloc(chunk_size + size_offset, sizeof(uint8_t));
                this->stream->ReadBytes(chunk_data, chunk_size + size_offset);
                if (chunk_size % 2 != 0 && this->stream->IsEndOfStream()) {
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->CurrentByte() == 0) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() > 1 && this->stream->CurrentByte() == this->stream->PeekByte()) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() == 1) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->paddingBeforeTag()) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0) {
                    printf("IFF SAX: Expected padding byte not found after chunk %s\n", chunk_stype.c_str());
                }
                events.at(chunk_stype)(chunk_data, chunk_size + size_offset);
                read += (chunk_size + size_offset);
                free(chunk_data);
            } else {
                printf("%s not handled\n", chunk_stype.c_str());
                if (chunk_size + size_offset > this->stream->GetSize() - this->stream->GetCurrentPosition()) {
                    printf("IFF SAX: chunk %s annonce %zu octets, il en reste %zu (conteneur %.4s de %zu octets, fichier '%s')\n", chunk_stype.c_str(), (size_t)(chunk_size + size_offset), this->stream->GetSize() - this->stream->GetCurrentPosition(), (const char *)this->data, this->size, this->path);
                }
                std::vector<uint8_t> dump = this->stream->ReadBytes(chunk_size + size_offset);
                if (chunk_size % 2 != 0 && this->stream->IsEndOfStream()) {
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->CurrentByte() == 0) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() > 1 && this->stream->CurrentByte() == this->stream->PeekByte()) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() == 1) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0 && this->paddingBeforeTag()) {
                    this->stream->MoveForward(1);
                    read++;
                } else if (chunk_size % 2 != 0) {
                    printf("IFF SAX: Expected padding byte not found after chunk %s\n", chunk_stype.c_str());
                }
                read += (chunk_size+ size_offset );
            }
        } else {
            size_t chunk_size = this->stream->ReadUInt32BE();
            if (chunk_size % 2 != 0) {
                //chunk_size++;
            }
			if (chunk_size > this->size) {
				chunk_size = size-4;
				stream->MoveBackward(4);
                read -= 4;
			}
            read += 4;
            if (events.count(chunk_stype.c_str()) > 0) {
                if (chunk_size > 0) {
                    if (chunk_size > this->stream->GetSize() - this->stream->GetCurrentPosition()) {
                        printf("IFF SAX: chunk %s annonce %zu octets, il en reste %zu (conteneur %.4s de %zu octets, fichier '%s')\n", chunk_stype.c_str(), (size_t)(chunk_size), this->stream->GetSize() - this->stream->GetCurrentPosition(), (const char *)this->data, this->size, this->path);
                    }
                    uint8_t * chunk_data = (uint8_t *)calloc(chunk_size, sizeof(uint8_t));
                    this->stream->ReadBytes(chunk_data, chunk_size);
                    if (chunk_size % 2 != 0 && this->stream->IsEndOfStream()) {
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->CurrentByte() == 0) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() > 1 && this->stream->CurrentByte() == this->stream->PeekByte()) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() == 1) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->paddingBeforeTag()) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0) {
                        printf("IFF SAX: Expected padding byte not found after chunk %s\n", chunk_stype.c_str());
                    }
                    events.at(chunk_stype.c_str())(chunk_data, chunk_size);
                    free(chunk_data);
                } else {
                    events.at(chunk_stype.c_str())(NULL, 0);
                }
                read += chunk_size;
            } else {
                printf("%s not handled\n", chunk_stype.c_str());
                if (chunk_size > 0) {
                    //std::vector<uint8_t> dump = this->stream->ReadBytes(chunk_size);
                    if (chunk_size > this->stream->GetSize() - this->stream->GetCurrentPosition()) {
                        printf("IFF SAX: chunk %s annonce %zu octets, il en reste %zu (conteneur %.4s de %zu octets, fichier '%s')\n", chunk_stype.c_str(), (size_t)(chunk_size), this->stream->GetSize() - this->stream->GetCurrentPosition(), (const char *)this->data, this->size, this->path);
                    }
                    this->stream->MoveForward(chunk_size);
                    if (chunk_size % 2 != 0 && this->stream->IsEndOfStream()) {
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->CurrentByte() == 0) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() > 1 && this->stream->CurrentByte() == this->stream->PeekByte()) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->stream->GetSize() - this->stream->GetCurrentPosition() == 1) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0 && this->paddingBeforeTag()) {
                        this->stream->MoveForward(1);
                        read++;
                    } else if (chunk_size % 2 != 0) {
                        printf("IFF SAX: Expected padding byte not found after chunk %s\n", chunk_stype.c_str());
                    }
                    read += chunk_size;
                }
            }
        }
    }
}

static bool isChunkTagByte(uint8_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
}

// un chunk commence en offset : nom de 4 caractères, puis une taille qui tient dans les données
bool IFFSaxLexer::chunkStartsAt(size_t offset) {
    if (offset + 8 > this->size) {
        return false;
    }
    for (size_t k = 0; k < 4; k++) {
        if (!isChunkTagByte(this->data[offset + k])) {
            return false;
        }
    }
    size_t chunk_size = ((size_t)this->data[offset + 4] << 24) | ((size_t)this->data[offset + 5] << 16) | ((size_t)this->data[offset + 6] << 8) | (size_t)this->data[offset + 7];
    return offset + 8 + chunk_size <= this->size;
}

size_t IFFSaxLexer::childrenEnd(size_t start, size_t length) {
    size_t end = 0;
    while (end < length) {
        if (start + end + 8 > this->size) {
            return length;
        }
        ByteStream header(this->data + start + end, this->size - start - end);
        std::vector<uint8_t> tag = header.ReadBytes(4);
        for (uint8_t c : tag) {
            if (!isChunkTagByte(c)) {
                return length;
            }
        }
        size_t child_size = header.ReadUInt32BE();
        end += 8 + child_size;
        if (end < length && child_size % 2 != 0) {
            end++;
        }
    }
    return end;
}

bool IFFSaxLexer::safeChunkEnd(size_t offset) {
    if (offset > this->size) {
        return false;
    }
    if (offset == this->size || offset + 1 == this->size) {
        return true;
    }
    return this->chunkStartsAt(offset) || this->chunkStartsAt(offset + 1);
}

// Wings of Glory : l'octet de bourrage qui suit un chunk de taille impaire n'est pas toujours nul (PUPPIT.IFF, CAMLPITG.IFF) ;
// il est sauté quand un chunk commence juste après, et pas à la position courante.
bool IFFSaxLexer::paddingBeforeTag() {
    size_t position = this->stream->GetCurrentPosition();
    return this->chunkStartsAt(position + 1) && !this->chunkStartsAt(position);
}
