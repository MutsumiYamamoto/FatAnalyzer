#pragma once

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


struct DisplayOption
{
	bool showClusterChain = false;
};


