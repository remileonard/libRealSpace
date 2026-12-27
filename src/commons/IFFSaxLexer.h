//
//  IffSaxLexer.h
//  libRealSpace
//
//  Created by R�mi LEONARD on 08/08/2024.
//

#pragma once

#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <vector>
#include <functional>
#include <string>
#include <unordered_map>

#include "ByteStream.h"


class IFFSaxLexer {

public:

	IFFSaxLexer();
	~IFFSaxLexer();

	bool InitFromFile(const char* filepath, std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> events);
	bool InitFromRAM(uint8_t* data, size_t size, std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> events);
	int size_offset = -4;

private:

	void Parse(std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> events);
	bool paddingBeforeTag();
	bool chunkStartsAt(size_t offset);
	size_t childrenEnd(size_t start, size_t length);
	bool safeChunkEnd(size_t offset);

	ByteStream *stream;
	uint8_t* data;
	size_t size;

	char path[512];
};