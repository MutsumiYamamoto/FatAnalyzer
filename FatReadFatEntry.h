#pragma once

#include <cstdint>
#include <fstream>

// Read a FAT entry for a given cluster number
uint32_t ReadFatEntry(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t cluster);