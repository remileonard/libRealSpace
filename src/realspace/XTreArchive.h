//
//  XTreArchive.h
//  libRealSpace
//
//  Archive XTRE de Wings of Glory (FLIGHTHD.TRE, FLIGHTCD.TRE), lue par le programme du vol GLORY.EXE
//  (strike_commander_re/analysis/wings/README.md § 7.2 et § 7.3). L'index ne contient pas les noms, seulement leur
//  hachage : un fichier se trouve en hachant le nom demandé. Les fichiers sont stockés en clair, en LZW ou en LZ77 ;
//  ils sont décompressés à la première demande, puis gardés.
//

#pragma once

#include <stdint.h>
#include <string>
#include <unordered_map>
#include <vector>
#include "TreArchive.h"

class XTreArchive {
public:
    XTreArchive();
    ~XTreArchive();

    // Vrai si les données commencent par l'en-tête 'XTRE'.
    static bool IsXtre(const uint8_t *data, size_t size);
    // Hachage d'un nom (GLORY.EXE, 91CD6h) : chemin complet mis en majuscules ; pour chaque octet, rotation de h de
    // 3 bits à gauche, puis ajout de l'octet.
    static uint32_t Hash(const char *name);

    bool InitFromRAM(const char *name, uint8_t *data, size_t size);
    inline bool IsValid(void) {
        return this->valid;
    }
    // Fichier du nom donné (« ..\..\DATA\TERRAIN\MAP2.PAK », casse indifférente) ; nullptr s'il n'est pas dans
    // l'index. L'entrée rendue porte le nom demandé, en majuscules ; elle reste à l'archive, qui la libère.
    TreEntry *GetEntryByName(const char *entryName);
    // Fichier dont le hachage est donné ; nullptr s'il n'est pas dans l'index ou si plusieurs noms ont ce hachage
    // (liste de collisions : il faut le nom).
    TreEntry *GetEntryByHash(uint32_t hash);
    // Vrai si le hachage désigne une liste de collisions.
    bool IsCollision(uint32_t hash);
    // Hachages de l'index, dans l'ordre de l'index, cases vides exclues.
    std::vector<uint32_t> GetHashes(void);
    // Nombre d'enregistrements de la table des fichiers (certains peuvent n'être désignés par aucun hachage).
    size_t GetNumFiles(void);
    void List(FILE *output);

private:
    // En-tête de 24 octets : 'XTRE', 0, début et fin de l'index des hachages, début de la table des fichiers, début
    // des données.
    char path[512];
    uint8_t *data{ nullptr };
    size_t size{ 0 };
    bool valid{ false };
    uint32_t hash_start{ 0 };
    uint32_t hash_end{ 0 };
    uint32_t files_start{ 0 };
    uint32_t data_start{ 0 };
    // Fichiers déjà lus, par position de leur enregistrement dans la table des fichiers.
    std::unordered_map<uint32_t, TreEntry *> loaded;
    // Données décompressées, libérées avec l'archive.
    std::vector<uint8_t *> buffers;

    uint32_t ReadU32(size_t offset);
    uint32_t FindRecord(uint32_t hash);
    uint32_t FindInCollisionList(uint32_t list, uint32_t hash, const std::string &upperName);
    TreEntry *ReadRecord(uint32_t record, const std::string &name);
    static bool DecodeLZW(const uint8_t *src, size_t srcSize, uint8_t *dst, size_t size);
    static bool DecodeLZ(const uint8_t *src, size_t srcSize, uint8_t *dst, size_t size);
};
