//
//  AssetManager.h
//  libRealSpace
//
//  Created by Fabien Sanglard on 1/25/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#pragma once
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_map>
#include "../engine/Loader.h"

#include "TreArchive.h"
// Structure pour stocker le Root Directory Record (selon ISO9660)
struct RootDirectoryRecord {
    uint8_t recordLength;         // Longueur du record
    uint8_t extAttrRecordLength;  // Longueur de l'enregistrement des attributs étendus
    uint32_t extentLocation;      // LBA de début (LSB, on ignore le MSB ici)
    uint32_t dataLength;          // Taille des données (LSB)
    uint8_t recordingDate[7];     // Date et heure d'enregistrement
    uint8_t fileFlags;            // Attributs (bit 1 = répertoire, etc.)
    uint8_t fileUnitSize;         // Taille d'un bloc (pour fichiers intercalés)
    uint8_t interleaveGapSize;    // Taille du gap
    uint16_t volumeSequenceNumber;// Numéro de séquence du volume
    uint8_t fileIdentifierLength; // Longueur du nom de l'entrée
    std::string fileIdentifier;   // Nom du fichier/dossier
};
// Structure pour stocker les informations du Primary Volume Descriptor ISO9660
struct PrimaryVolumeDescriptor {
    uint8_t volumeDescriptorType;         // Offset 0 (doit être 1)
    std::string standardIdentifier;         // Offset 1-5 (doit être "CD001")
    uint8_t volumeDescriptorVersion;        // Offset 6
    std::string systemIdentifier;           // Offset 8-39 (32 octets)
    std::string volumeIdentifier;           // Offset 40-71 (32 octets)
    uint32_t volumeSpaceSize;               // Offset 80-83 (LSB)
    uint16_t volumeSetSize;                 // Offset 88-89 (LE)
    uint16_t volumeSequenceNumber;          // Offset 92-93 (LE)
    uint16_t logicalBlockSize;              // Offset 96-97 (LE)
    uint32_t pathTableSize;                 // Offset 100-103 (LE)
    uint32_t LPathTableLocation;            // Offset 108-111
    RootDirectoryRecord rootDirectoryRecord;// Root Directory Record (début à l'offset 156)
    std::string volumeSetIdentifier;        // Offset 190-317 (128 octets)
    std::string publisherIdentifier;        // Offset 318-445 (128 octets)
    std::string dataPreparerIdentifier;     // Offset 446-573 (128 octets)
    std::string applicationIdentifier;      // Offset 574-701 (128 octets)
    // D'autres champs (copyright, dates, etc.) peuvent être ajoutés au besoin.
};

// Structure de stockage d'une entrée de fichier (ou répertoire)
struct FileEntry {
    bool isDirectory;
    int position;   // LBA de début dans l'image (en secteurs)
    int size;       // Taille en octets
    // Vous pouvez ajouter d'autres champs si besoin (dates, attributs, etc.)
};

struct FileData {
    uint8_t* data;
    size_t size;
};

class AssetManager{
private:
    bool isIsoImage{false};
    std::string *basePath;
    std::unordered_map<std::string, FileData*> cacheFileData;
    
    std::unordered_map<std::string, FileEntry> fileContents;
    bool ExtractPrimaryVolumeDescriptor(std::ifstream &isoFile, PrimaryVolumeDescriptor &pvd);
    bool ExtractFileListFromRootDirectory(std::ifstream &isoFile, const PrimaryVolumeDescriptor &pvd);
    FileData *ReadFileEntry(const FileEntry &entry, const std::string &isoPath);
    Loader &loader = Loader::getInstance();
    inline static std::unique_ptr<AssetManager> s_instance{};
    std::mutex progressMutex;

public:
    std::unordered_map<std::string, TreEntry *> treEntries;
    enum TreID {TRE_GAMEFLOW, TRE_OBJECTS, TRE_MISC, TRE_SOUND, TRE_MISSIONS,TRE_TEXTURES } ;
    std::string conv_pak_filename;
    std::string option_filename;
    std::string gameflow_filename;
    std::string optshps_filename;
    std::string optpals_filename;
    std::string optfont_filename;
    std::string navmap_filename;
    std::string navmap_add_filename;
    std::string conv_data_filename;
    std::string convpak_filename;
    std::string conv_pal_filename;
    std::string txm_filename;
    std::string acc_filename;
    

    std::string object_root_path;
    std::string mission_root_path;
    std::string intel_root_path;
    std::string sound_root_path;
    std::string texture_root_path;
    std::string gameflow_root_path;
    std::vector<TreArchive*> tres;

    static AssetManager& getInstance() {
        static std::mutex instanceMutex;
        std::lock_guard<std::mutex> lock(instanceMutex);
        if (!AssetManager::hasInstance()) {
            AssetManager::setInstance(std::make_unique<AssetManager>());
        }
        AssetManager& instance = AssetManager::instance();
        return instance;
    };
    static AssetManager& instance() {
        return *s_instance;
    }
    static void setInstance(std::unique_ptr<AssetManager> inst) {
        s_instance = std::move(inst);
    }
    static bool hasInstance() { return (bool)s_instance; }

    // Virtuelles pour qu'un autre jeu monte ses propres archives (WOGAssetManager : archives XTRE de Wings of Glory).
    virtual TreEntry *GetEntryByName(std::string name);
    AssetManager();
    virtual ~AssetManager();
    bool ReadISOImage(const std::string& isoPath);
    FileData *GetFileData(const std::string fileName);
    void writeFileData(const std::string fileName, FileData *fileData);
    void SetBase(const char* base);
    // Les chemins des fichiers, les mêmes pour tous les jeux sauf ceux donnés en paramètre
    void setPaths(const std::string &gameflow, const std::string &options, const std::string &conv_data, const std::string &convpak, const std::string &navmap);
    void init(void);
    virtual void init(std::vector<std::string> nameIds);
};
