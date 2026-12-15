#pragma once

#include <cstdint>

#pragma pack(push,1)
struct FAT32BootSector
{
	uint8_t jumpBoot[3];			// Jump instruction to boot code
	char oemName[8];				// OEM Name

	uint16_t bytesPerSector;		// Bytes per sector
	uint8_t sectorsPerCluster;		// Sectors per cluster
	uint16_t reservedSectorCount;   // Number of reserved sectors
	uint8_t numFATs;				// Number of FATs

	uint16_t rootEntryCount;		// Number of root directory entries (FAT12/16 only)
	uint16_t totalSectors16;		// Total number of sectors (FAT12/16 only)

	uint8_t media;					// Media descriptor

	uint16_t fatSize16;				// Size of each FAT (FAT12/16 only)
	uint16_t sectorsPerTrack;		// Sectors per track
	uint16_t numberOfHeads;			// Number of heads
	uint32_t hiddenSectors;			// Number of hidden sectors

	uint32_t totalSectors32;		// Total number of sectors (FAT32 only)

	// FAT32 specific fields
	uint32_t fatSize32;				// Size of each FAT (FAT32 only)

	uint16_t extFlags;				// Extended flags
	uint16_t fsVersion;				// File system version

	uint32_t rootCluster;			// Cluster number of the root directory (FAT32 only)

	uint16_t fsInfo;				// File system information sector number
	uint16_t backupBootSector;		// Backup boot sector location

	uint8_t reserved[12];			// Reserved for future use

	// Extended boot record fields
	uint8_t driveNumber;			// Drive number (0x80 for hard disk)
	uint8_t reserved1;				// Reserved for future use
	uint8_t bootSignature;			// Extended boot signature (0x29 indicates that the next three fields are valid)	

	uint32_t volumeID;				// Volume ID (serial number)

	char volumeLabel[11];			// Volume label (padded with spaces)
	char fileSystemType[8];			// File system type (e.g., "FAT32   ")

	char bootCode[420];				// Boot code (padding to make the structure 512 bytes)
	uint16_t bootSectorSignature;	// Boot sector signature (0xAA55)
};
#pragma pack(pop)



// Print information about the boot sector
void PrintBootSectorInfo(
    const FAT32BootSector& boot);

int ReadBootSector();


#pragma pack(push,1)
struct exFATBootSector
{
	uint8_t jumpBoot[3];				// Jump instruction to boot code
	char fileSystemName[8];				// "EXFAT   "ÅiññîˆÇ…ãÛîí3ï∂éöÅj
	uint8_t mustBeZero[53];				// Reserved and must be zero

	uint64_t partitionOffset;			// Partition offset in sectors
	uint64_t volumeLength;				// Volume length in sectors
	uint32_t fatOffset;					// FAT offset in sectors from the start of the volume
	uint32_t fatLength;					// FAT length in sectors
	uint32_t clusterHeapOffset;			// Cluster heap offset in sectors from the start of the volume
	uint32_t clusterCount;				// Number of clusters in the cluster heap
	uint32_t firstClusterOfRootDirectory;	// First cluster of the root directory
	uint32_t volumeSerialNumber;		// Volume serial number
	uint16_t fileSystemRevision;		// exFAT file system revision
	uint16_t volumeFlags;				// Volume status flags
	uint8_t bytesPerSectorShift;		// Log2 bytes per sector
	uint8_t sectorsPerClusterShift;		// Log2 sectors per cluster
	uint8_t numberOfFats;				// Number of FATs
	uint8_t driveSelect;				// Drive number used by boot code
	uint8_t percentInUse;				// Percentage of allocated clusters
	uint8_t reserved[7];				// Reserved and must be zero

	uint8_t bootCode[390];				// Boot code
	uint16_t bootSectorSignature;		// Boot sector signature (0xAA55)
};
#pragma pack(pop)

static_assert(sizeof(exFATBootSector) == 512, "exFAT boot sector must be 512 bytes");

