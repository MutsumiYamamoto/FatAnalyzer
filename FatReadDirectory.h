#pragma once

#include <cstdint>
#include <fstream>

#include "FatReadBootSector.h"
#include "FatReadDirectoryEntry.h"

struct DisplayOption
{
	bool showClusterChain = false;
};

// Read a FAT entry for a given cluster number
uint32_t ReadFatEntry(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t cluster);

// Convert a cluster number to a byte offset in the file
uint64_t ClusterToOffset(
	const FAT32BootSector& boot,
	uint32_t cluster);

// Check if a cluster number indicates the end of a cluster chain
bool IsEndOfChain(
	uint32_t cluster);


// Check if a directory entry represents a directory
bool IsDirectory(
	const DirectoryEntry& entry);

// Print the cluster chain starting from a given cluster
void PrintClusterChain(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t startCluster);

// Read and print the contents of a directory starting from a given cluster
void ReadDirectory(
	std::ifstream& file,            // Reference to the input file stream
	const FAT32BootSector& boot,    // Reference to the FAT32 boot sector structure
	uint64_t fatOffset,             // Offset of the FAT in bytes
	uint32_t startCluster,          // Starting cluster number of the directory
	int depth,                  // Depth of the directory for indentation
	const DisplayOption& option = DisplayOption{});


int ReadRootDirectory(bool showClusterChain = false);

