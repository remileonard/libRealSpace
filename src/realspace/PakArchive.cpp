//
//  PakArchive.cpp
//  libRealSpace
//
//  Created by fabien sanglard on 12/29/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//

#include "PakArchive.h"
#include "../commons/PKWareDecompressor.h"
#include "../commons/SpeechDecompressor.h"
#include <errno.h>

PakArchive::PakArchive() :
    initalizedFromFile(false),
   ready(false){
    
}

PakArchive::~PakArchive(){
    //delete[] this->data;
}

void PakArchive::release() {
    for (auto entry : this->entries) {
        delete entry;
    }
    this->entries.clear();
    for (auto buffer : this->unpacked) {
        delete[] buffer;
    }
    this->unpacked.clear();
}



void PakArchive::Parse(void){
    if (this->size < 4){
        printf("'%s' is not a PAK archive !.\n",this->path);
        return;
    }
    uint32_t advertisedSize = stream.ReadUInt32LE();
    
    if (advertisedSize != this->size){
        printf("'%s' is not a PAK archive !.\n",this->path);
        return;
    }
    
    ready = true;
    
    ByteStream peek(this->stream);
    uint32_t offset = peek.ReadUInt32LE();
    offset &= 0x00FFFFFF ; //Remove the leading 0xE0
    
    size_t numEntries = (offset-4)/4;
    
    // Position sur 29 bits, type sur les 3 bits du haut : visible seulement dans une archive de plus de 16 Mo (CDCONVNS.PAK)
    bool large = this->size > 0x00FFFFFF;
    uint32_t position_mask = large ? 0x1FFFFFFF : 0x00FFFFFF;
    //First to read all the offsets
    for(int i =0 ; i < numEntries ; i ++){
        offset = stream.ReadUInt32LE();
        PakEntry* entry = new PakEntry();
        entry->type = (offset & ~position_mask) >> 24;
        offset &= position_mask; //Remove the leading 0xE0 or 0xFF
        entry->data = this->data + offset;
        entries.push_back(entry);
    }

    //Second pass to calculate the sizes.
    int i =0;
    for( ; i < numEntries-1 ; i ++){
        PakEntry* entry = entries[i];
        entry->size = entries[i+1]->data - entry->data;
        if (entry->size < 0) {
            entry->size = 0;
        }
    }
    

    PakEntry* entry = entries[i];
    entry->size = (this->data + this->size) - entries[i]->data;

    for (auto entry: this->entries) {
        if (entry->type == 32 && entry->size > 4) {
            LZBuffer lzbuffer;
            size_t csize = 0;
            uint8_t *dt = lzbuffer.DecodeLZW(entry->data+4, entry->size-4, csize);
            entry->data = dt;
            entry->size = csize;
            entry->type = 0; // Reset type to 0 after decompression.
        }
        // Type 5 (octet de type 0xA0) : sons de Pacific Strike compressés (PakReader_ReadEntry_75C8 → sub_1C574).
        if (entry->type == 160 && entry->size > 4) {
            SpeechDecompressor decompressor;
            size_t decompressedSize = 0;
            entry->data = decompressor.Decompress(entry->data, entry->size, decompressedSize);
            this->unpacked.push_back(entry->data);
            entry->size = decompressedSize;
            entry->type = 0;
        }
        if (entry->type == 96 && entry->size > 4) {
            PKWareDecompressor decompressor;
            uint16_t check_uncompressed_size = *(uint16_t *)(entry->data);
            uint8_t *compressed = entry->data + 4;
            size_t compressedSize = entry->size - 4;
            size_t decompressedSize = 0;
            uint8_t *decompressed = decompressor.DecompressPKWare (compressed, compressedSize, decompressedSize);
            if (decompressedSize != (size_t)check_uncompressed_size) {
                printf("Warning: PKWare decompression size mismatch: expected %d, got %zu\n", check_uncompressed_size, decompressedSize);
            }
            entry->data = decompressed;
            this->unpacked.push_back(decompressed);
            uint16_t *check_size_ptr = (uint16_t *)(entry->data);
            entry->size = decompressedSize;
            entry->type = 0; // Reset type to 0 after decompression.
        } else if (entry->type == 96 && entry->size <= 4) {
            // This is likely an error case where the entry is marked as PKWare compressed but has no data.
            entry->data = nullptr;
            entry->size = 0;
            entry->type = PakEntry::EMPTY; // Mark as empty to avoid processing.
        }
    }   
    
}

bool PakArchive::InitFromFile(const char* filepath){
    char fullPath[512] ;
    fullPath[0] = '\0';
    
    strcat(fullPath, GetBase());
    strcat(fullPath, filepath);
    
    
    FILE* file = fopen(fullPath, "r+b");
    
    if (!file){
        printf("Unable to open PAK archive: '%s'.\n",filepath);
        return false;
    }
    
    fseek(file, 0,SEEK_END);
    size_t fileSize = ftell(file);
    fseek(file,0 ,SEEK_SET);
    
    uint8_t* fileData = new uint8_t[fileSize];
    fread(fileData, 1, fileSize, file);
    
    initalizedFromFile = true;
    
    InitFromRAM(filepath,fileData,fileSize);
    
    
    fclose(file);
    
    return true;

}

void PakArchive::InitFromRAM(const char* name,uint8_t* data, size_t size){
    
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lz;
        size_t csize = 0;
        uint8_t *uncompressed_data = lz.DecodeLZW(data+6, size-6, csize);
        data = uncompressed_data;
        size = csize;        
    }

    strcpy(this->path,name);
    
    this->data = data;
    this->size = size;
    
    stream.Set(this->data, this->size);
    
    ready = false;
    
    Parse();

}

bool PakArchive::Decompress(const char* dstDirectory,const char* extension){
    
    const char* suffix = ".CONTENT/";
    const char* filePattern = "FILE%d.%s";
    char fullDstPath[512];
    
    printf("Decompressing PAK %s (size: %zu bytes)\n.",this->path,this->size);
    
    for( size_t i = 0 ; i < this->entries.size() ; i++){
        
        PakEntry* entry = entries[i];
        
        if(entry->size == 0)
            continue;
        
        //Build dst path
        fullDstPath[0] = '\0';
        strcat(fullDstPath, dstDirectory);
        
        //Make sure we have a slash at the end of the dst.
        size_t pathLength = strlen(fullDstPath);
        if (fullDstPath[pathLength-1] != '/')
            strcat(fullDstPath,"/");
        
        //Append the PAK archive name
        strcat(fullDstPath, this->path);
        
        //Append the subdirectory name.
        strcat(fullDstPath, suffix);
        
        
        sprintf(fullDstPath+strlen(fullDstPath),filePattern,i,extension);
        //Convert '\\' to '/'
        size_t sizeFullPath = strlen(fullDstPath);
        for (int i =0 ; i < sizeFullPath ; i++){
            if (fullDstPath[i] =='\\')
                fullDstPath[i] = '/';
        }
        
        //Make sure we have all the directories
        CreateDirectories(fullDstPath);
        
        
        //Write content.
        FILE* dstFile = fopen(fullDstPath, "w+b");
        
        
        if (dstFile == NULL){
            printf("Unable to create destination file: '%s'.\n",fullDstPath);
            continue;
        }
        
        size_t byteWritten = fwrite(entry->data,1, entry->size, dstFile);
        
        if (byteWritten != entry->size){

            printf("*Error while writing entry (errono: %s) size(size: %zu).\n",strerror(errno),entry->size);
        }
        else
            printf("Extracted file: '%s. (size: %zu).'\n",fullDstPath,entry->size);
        fclose(dstFile);
        
        
    }

    return true;
}

size_t PakArchive::GetNumEntries(void){
    return this->entries.size();
}

PakEntry* PakArchive::GetEntry(size_t index){
    if (index < this->entries.size()) {
        return this->entries[index];
    }
    return nullptr;
}

void PakArchive::List(FILE* output){
    fprintf(output,"Listing content of PAK archives '%s'\n",this->path);
    for(size_t i =0; i < GetNumEntries() ; i++){
        PakEntry* entry = entries[i];
        if (entry->size != 0)
            fprintf(output,"    Entry [%3zu] offset[0x%8zu] size: %zu bytes, type: %X.\n",i,entry->data-this->data, entry->size,entry->type);
        else
            fprintf(output,"    Entry [%3zu] offset[0x%8zu] size: %zu bytes, type: %X (DUPLICATE).\n",i,entry->data-this->data, entry->size,entry->type);
    }
}


void PakArchive::GuessPakEntryContent(PakEntry* entry){
    
}

void PakArchive::GuessContent(FILE* output){
    for(size_t i=0 ; i < entries.size() ; i++){
        GuessPakEntryContent(entries[i]);
    }
}


char* PakArchive::GetName(void){
    return this->path;
}