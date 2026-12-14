#pragma once

#include <cstdint>
#include <fstream>
#include <string>

#pragma pack(push,1)
struct DirectoryEntry
{
	char name[11];				// File name (8 characters) + extension (3 characters)

	uint8_t attr;				// File attributes (e.g., read-only, hidden, system, volume label, directory, archive)
	uint8_t ntReserved;			// Reserved for use by Windows NT
	uint8_t createTimeTenths;	// Millisecond stamp at file creation time

	uint16_t createTime;		//	Time of file creation
	uint16_t createDate;		// Date of file creation

	uint16_t lastAccessDate;	// Date of last access

	uint16_t firstClusterHigh;	// High word of the first cluster number (FAT32 only)

	uint16_t writeTime;			// Time of last write
	uint16_t writeDate;			// Date of last write

	uint16_t firstClusterLow;	// Low word of the first cluster number

	uint32_t fileSize;			// Size of the file in bytes
};
#pragma pack(pop)




// Create a short name from a directory entry
std::string CreateShortName(
	const DirectoryEntry& entry);

// Get the cluster number from a directory entry
uint32_t GetClusterNumber(
	const DirectoryEntry& entry);

// Print information about a directory entry
void PrintDirectoryEntry(
	const DirectoryEntry& entry);
