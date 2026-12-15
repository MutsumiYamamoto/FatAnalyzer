#pragma once

#include <cstdint>
#include <cstddef>
#include <fstream>


void DumpFatRaw(
	std::ifstream& file,
	uint64_t fatOffset,
	size_t bytesToDump);

int ShowDumpFatRaw();

// Dump FAT entries from start to end cluster numbers
void DumpFatEntries(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t start,
	uint32_t end);


int ShowDumpFatEntries();

int ShowDumpFileData();
