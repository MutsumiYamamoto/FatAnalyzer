#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include "FatBootReader.h"


//
uint32_t ReadFatEntry(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t cluster)
{
    uint64_t pos =
        fatOffset + cluster * 4;

    file.seekg(pos);

    uint32_t value;

    file.read(
        reinterpret_cast<char*>(&value),
        sizeof(value));

    return value & 0x0FFFFFFF;
}

//
uint32_t GetNextCluster(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t cluster)
{
    return ReadFatEntry(
        file,
        fatOffset,
        cluster);
}


//
std::string CreateShortName(
    const DirectoryEntry& entry)
{
    std::string name(
        entry.name,
        entry.name + 8);

    std::string ext(
        entry.name + 8,
        entry.name + 11);

    while (!name.empty() &&
        name.back() == ' ')
    {
        name.pop_back();
    }

    while (!ext.empty() &&
        ext.back() == ' ')
    {
        ext.pop_back();
    }

    if (!ext.empty())
    {
        name += ".";
        name += ext;
    }

    return name;
}

// Convert a cluster number to a byte offset in the file
uint64_t ClusterToOffset(
    const FAT32BootSector& boot,
    uint32_t cluster)
{
    uint32_t firstDataSector =
        boot.reservedSectorCount +
        (boot.numFATs * boot.fatSize32);

    uint64_t sector =
        firstDataSector +
        ((uint64_t)cluster - 2)
        * boot.sectorsPerCluster;

    return sector * boot.bytesPerSector;
}


int main()
{
    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{};

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }

    std::cout 
        << "Jmp Boot            : "
        << std::hex
        << static_cast<int>(boot.jumpBoot[0]) 
        << ", " << static_cast<int>(boot.jumpBoot[1]) 
        << ", " << static_cast<int>(boot.jumpBoot[2]) 
        << std::endl;

    std::cout 
        << "OEM Name            : "
        << std::string(boot.oemName, 8) 
        << std::endl;


    std::cout 
        << "Bytes Per Sector    : "        
        << boot.bytesPerSector        
        << std::endl;

    std::cout 
        << "Sectors Per Cluster : "        
        << static_cast<int>(boot.sectorsPerCluster)        
        << std::endl;

    std::cout 
        << "Reserved Sectors Cnt: "        
        << boot.reservedSectorCount        
        << std::endl;

    std::cout 
        << "Number Of FATs      : "        
        << static_cast<int>(boot.numFATs)        
        << std::endl;

    std::cout
        << "rootEntryCount      : "
        << boot.rootEntryCount
        << std::endl;

	std::cout
		<< "Total Sectors 16    : "
		<< boot.totalSectors16
		<< std::endl;

	std::cout
		<< "Media               : "
		<< std::hex
		<< static_cast<int>(boot.media)
		<< std::endl;

	std::cout
		<< "FAT Size 16         : "
		<< boot.fatSize16
		<< std::endl;

	std::cout
		<< "Sectors Per Track   : "
		<< boot.sectorsPerTrack
		<< std::endl;
    
	std::cout
		<< "Number Of Heads     : "
		<< boot.numberOfHeads
		<< std::endl;

	std::cout
		<< "Hidden Sectors      : "
		<< boot.hiddenSectors
		<< std::endl;

    std::cout
		<< "Total Sectors 32    : "
		<< boot.totalSectors32
		<< std::endl;


	// FAT32 specific fields
	std::cout << "===== FAT32 specific fields:" << std::endl;

    std::cout 
        << "Sectors Per FAT     : "        
        << boot.fatSize32        
        << std::endl;

    std::cout
		<< "Ext Flags           : "
		<< boot.extFlags
		<< std::endl;

    std::cout
		<< "FS Version          : "
		<< boot.fsVersion
		<< std::endl;

    std::cout 
        << "Root Cluster        : "        
        << boot.rootCluster        
        << std::endl;

	std::cout
		<< "FS Info             : "
		<< boot.fsInfo
		<< std::endl;

    std::cout
		<< "Backup Boot Sector  : "
		<< boot.backupBootSector
		<< std::endl;

    std::cout
		<< "Drive Number        : "
		<< static_cast<int>(boot.driveNumber)
		<< std::endl;

	std::cout
		<< "Boot Signature      : "
		<< std::hex
		<< static_cast<int>(boot.bootSignature)
		<< std::endl;

    std::cout
		<< "Volume ID           : "
		<< std::hex
		<< boot.volumeID
		<< std::endl;

	std::cout
		<< "Volume Label        : "
		<< std::string(boot.volumeLabel, 11)
		<< std::endl;

	std::cout
		<< "File System Type    : "
		<< std::string(boot.fileSystemType, 8)
		<< std::endl;

	std::cout
		<< "Boot Code           : "
		<< std::hex
		<< std::setfill('0')
		<< std::setw(2)
		<< static_cast<int>(boot.bootCode[0])
		<< " "
		<< std::setw(2)
		<< static_cast<int>(boot.bootCode[1])
		<< " "
		<< std::setw(2)
		<< static_cast<int>(boot.bootCode[2])
		<< " "
		<< std::setw(2)
		<< static_cast<int>(boot.bootCode[3])
		<< std::endl;


    std::cout
		<< "Boot Sector Signature: "
		<< std::hex
		<< boot.bootSectorSignature
		<< std::endl;










	// Calculate the offset of the root directory
    
	std::cout << std::dec;  // Reset to decimal output

	// Calculate the offset of the root directory
    uint32_t firstDataSector =
		boot.reservedSectorCount +          // Skip reserved sectors
		(boot.numFATs * boot.fatSize32);    // FAT32 does not use rootEntryCount or fatSize16

    uint64_t rootDirOffset =
        (firstDataSector
			+ (static_cast<uint64_t>(boot.rootCluster) - 2)     // Cluster numbers start at 2
            * boot.sectorsPerCluster)
		        * boot.bytesPerSector;    // Calculate the offset of the root directory
 
	file.seekg(rootDirOffset);  // Move the file pointer to the root directory offset

    std::cout
        << "***** rootDirOffset = "
        << rootDirOffset
        << std::endl;

    std::cout
        << "***** File Size Position = "
        << file.tellg()
        << std::endl;

    if (!file)
    {
        std::cout << "seekg failed" << std::endl;
        return 1;
    }

	std::cout << std::setfill(' '); // Reset fill character to space


	// Read directory entries
    constexpr int MAX_ENTRIES = 256;

    for (int i = 0; i < MAX_ENTRIES; i++)
    {
		DirectoryEntry entry{}; // Initialize the entry to zero

        file.read(
			reinterpret_cast<char*>(&entry),    // Read a directory entry from the file
            sizeof(entry)); 
       
        if (!file)
        {
            break;
        }

        // 未使用
        if (static_cast<uint8_t>(entry.name[0]) == 0x00)
        {
            break;
        }

        // 削除済み
        if (static_cast<uint8_t>(entry.name[0]) == 0xE5)
        {
            continue;
        }

        // LFN
        if (entry.attr == 0x0F)
        {
            continue;
        }

        std::string filename =
			CreateShortName(entry);     // Create a short name from the directory entry

        uint32_t cluster =
            (static_cast<uint32_t>(
                entry.firstClusterHigh)
                << 16)
            |
            entry.firstClusterLow;
#if 0
        std::cout
            << std::left
            << std::setw(20)
            << filename
            << " Size="
            << std::setw(10)
            << entry.fileSize
            << " Cluster="
            << cluster
            << std::endl;

        std::cout
            << filename
            << " Attr="
            << std::hex
            << static_cast<int>(entry.attr)
            << std::dec
            << std::endl;
#endif
        constexpr uint8_t ATTR_DIRECTORY = 0x10;
        constexpr uint8_t ATTR_VOLUME_ID = 0x08;

        if (entry.attr & ATTR_VOLUME_ID)
        {
            std::cout << "[VOL] ";
        }
        else if (entry.attr & ATTR_DIRECTORY)
        {
            std::cout << "[DIR] ";
        }
        else
        {
            std::cout << "[FILE]";
        }

        std::cout
            << "Name=" << filename
            << " Attr=0x"
            << std::hex
            << static_cast<int>(entry.attr)
            << std::dec
            << " Size=" << entry.fileSize
            << " Cluster=" << cluster
            << std::endl;

    }





    return 0;
}
