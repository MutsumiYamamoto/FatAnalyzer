#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

#include <cerrno>
#include <cstring>

#include "FatBootReader.h"


// Create a short name from a directory entry
std::string CreateShortName(
    const DirectoryEntry& entry)
{
    std::string name(
        entry.name,
        entry.name + 8);

    std::string ext(
        entry.name + 8,
        entry.name + 11);

    //文字列があって空白で終わている場合は空白を削除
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

    //nameに.と拡張子を追加
    if (!ext.empty())
    {
        name += ".";
        name += ext;
    }

    return name;
}



// Print information about the boot sector
void PrintBootSectorInfo(
    const FAT32BootSector& boot)
{
    std::cout
        << "\n===== Bios Parameter Block =====\n";
    
    std::cout
        << std::hex
        << "Jmp Boot            : "
        << static_cast<int>(boot.jumpBoot[0])
        << ", " << static_cast<int>(boot.jumpBoot[1])
        << ", " << static_cast<int>(boot.jumpBoot[2])
        << std::endl;

    std::cout
        << "OEM Name            : "
        << std::string(boot.oemName, 8)
        << std::endl;


    std::cout
        << std::dec
        << "Bytes Per Sector    : "
        << boot.bytesPerSector
        << std::endl;

    std::cout
        << std::dec
        << "Sectors Per Cluster : "
        << static_cast<int>(boot.sectorsPerCluster)
        << std::endl;

    std::cout
        << std::hex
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
        << std::hex
        << "Media               : "
        << static_cast<int>(boot.media)
        << std::endl;

    std::cout
        << std::dec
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






    std::cout
        << "sizeof(FAT32BootSector) = "
        << std::dec
        << sizeof(FAT32BootSector)
        << std::endl;


}

// Get the cluster number from a directory entry
uint32_t GetClusterNumber(
    const DirectoryEntry& entry)
{
    return
        (static_cast<uint32_t>(
            entry.firstClusterHigh) << 16)
        |
        entry.firstClusterLow;
}

#if 0
// Calculate the offset of the root directory in bytes
uint64_t GetRootDirectoryOffset(
    const FAT32BootSector& boot) {

    // Calculate the offset of the root directory
    uint32_t firstDataSector =
        boot.reservedSectorCount +          // Skip reserved sectors
        (boot.numFATs * boot.fatSize32);    // FAT32 does not use rootEntryCount or fatSize16

    uint64_t rootDirOffset =
        (firstDataSector
            + (static_cast<uint64_t>(boot.rootCluster) - 2)     // Cluster numbers start at 2
            * boot.sectorsPerCluster)
        * boot.bytesPerSector;    // Calculate the offset of the root directory

    std::cout
        << "***** rootDirOffset = "
        << rootDirOffset
        << std::endl;


	return rootDirOffset;

}
#endif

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

// Print information about a directory entry
void PrintDirectoryEntry(
    const DirectoryEntry& entry) {

    std::string filename =
        CreateShortName(entry);     // Create a short name from the directory entry

    uint32_t cluster =
		GetClusterNumber(entry);    // Get the cluster number from the directory entry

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
        << " High=" << entry.firstClusterHigh
        << " Low=" << entry.firstClusterLow
        << std::endl;


}



// Check if a cluster number indicates the end of a cluster chain
bool IsEndOfChain(
    uint32_t cluster)
{
    return cluster >= 0x0FFFFFF8;
}


// Read a FAT entry for a given cluster number
uint32_t ReadFatEntry(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t cluster)
{
#if 0
    std::cout
        << "\n===== ReadFatEntry ====="
		<< "fatOffset="
        << fatOffset
        << " cluster="
        << cluster
        << std::endl;
#endif


    file.clear();
    file.seekg(fatOffset);
    file.peek();    //この処理がないとFATチェーンを途中から読めない

    uint64_t pos =
        fatOffset +
        static_cast<uint64_t>(cluster) * 4;

    file.clear();
    file.seekg(pos);

    uint32_t value = 0;

    file.read(
        reinterpret_cast<char*>(&value),
        sizeof(value));

    return value & 0x0FFFFFFF;
}


// Dump FAT entries from start to end cluster numbers
void DumpFatEntries(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t start,
    uint32_t end)
{

    std::cout
        << "\n===== Dump FAT entries ====="
 //       << fatOffset
        << std::endl;

    for (uint32_t c = start; c <= end; ++c)
    {
        uint32_t value =
            ReadFatEntry(
                file,
                fatOffset,
                c);

        std::cout
            << "FAT[" << c << "] = 0x"
            << std::hex
            << value
            << std::dec
            << std::endl;
    }
}

void DumpFatRaw(
    std::ifstream& file,
    uint64_t fatOffset,
    size_t bytesToDump)
{
    std::cout
        << "\n===== DUMP FAT RAW ====="
 //       << fatOffset
        << std::endl;

    file.clear();
    file.seekg(fatOffset);
    for (size_t i = 0; i < bytesToDump; ++i)
    {
        unsigned char c = 0;
        file.read(
            reinterpret_cast<char*>(&c),
            1);
        printf("%02X ", c);
        if ((i + 1) % 16 == 0)
        {
            printf("\n");
        }
    }


}


// Check if a directory entry represents a directory
bool IsDirectory(
    const DirectoryEntry& entry)
{
    return (entry.attr & 0x10) != 0;
}


// Print the cluster chain starting from a given cluster
void PrintClusterChain(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t startCluster)
{
//    std::cout
//        << "\n===== PrintClusterChain ====="
//        << fatOffset
//        << std::endl;
    
    uint32_t cluster = startCluster;

    while (!IsEndOfChain(cluster))
    {
        std::cout << cluster;

        uint32_t next =
            ReadFatEntry(
                file,
                fatOffset,
                cluster);

        if (IsEndOfChain(next))

        {
            std::cout
                << " -> EOF";
            break;
        }

        std::cout
            << " -> ";

        cluster = next;
    }

    std::cout << std::endl;
}

// Read and print the contents of a directory starting from a given cluster
void ReadDirectory(
	std::ifstream& file,            // Reference to the input file stream
	const FAT32BootSector& boot,    // Reference to the FAT32 boot sector structure
	uint64_t fatOffset,             // Offset of the FAT in bytes
	uint32_t startCluster,          // Starting cluster number of the directory
    int depth,                  // Depth of the directory for indentation
    const DisplayOption& option = DisplayOption{})
{
    std::set<uint32_t> visitedClusters;

    uint32_t currentCluster =
        startCluster;

    while (!IsEndOfChain(
		currentCluster))    // Continue until the end of the cluster chain
    {
		if (visitedClusters.count(currentCluster))  // Check for loop detection
        {
            std::cout
                << "Loop detected Cluster="
                << currentCluster
                << std::endl;
            break;
        }

		visitedClusters.insert(currentCluster); // Mark the current cluster as visited

        file.clear();
        file.seekg(fatOffset);
        file.peek();    //この処理がないとFATチェーンを途中から読めない

        uint64_t offset =
            ClusterToOffset(
                boot,
				currentCluster);    // Calculate the byte offset of the current cluster

        file.clear();
		file.seekg(offset); // Move the file read position to the calculated offset

        if (!file)
        {
            return;
        }

        size_t bytesPerCluster =
            boot.bytesPerSector *
			boot.sectorsPerCluster; // Calculate the number of bytes in a cluster

        size_t entryCount =
            bytesPerCluster /
			sizeof(DirectoryEntry); // Calculate the number of directory entries in the cluster

        std::vector<uint32_t> subDirectories;

        for (size_t i = 0;
            i < entryCount;
			i++)    // Loop through each directory entry in the cluster
        {
            DirectoryEntry entry{};

            file.read(
                reinterpret_cast<char*>(&entry),
                sizeof(entry));

            if (!file)
            {
                return;
            }

            // 未使用
            if ((uint8_t)entry.name[0] == 0x00)
            {
                break;
            }

            // 削除済み
            if ((uint8_t)entry.name[0] == 0xE5)
            {
                continue;
            }

            // LFN
            if (entry.attr == 0x0F)
            {
                continue;
            }

            std::string filename =
				CreateShortName(entry); // Create a short name from the directory entry

            uint32_t cluster =
				GetClusterNumber(entry);    // Get the cluster number from the directory entry

            //
            // インデント表示
            //
            for (int d = 0; d < depth; d++)
            {
                std::cout << "  ";
            }

			PrintDirectoryEntry(entry); // Print information about the directory entry

            if (option.showClusterChain && 
                !IsDirectory(entry) &&
                cluster != 0)
            {
                // 現在位置を保存
                std::streampos currentPos =
                    file.tellg();

                for (int d = 0; d < depth + 1; d++)
                {
                    std::cout << " ";
                }

                std::cout
                    << "Chain : ";

                //クラスタチェーンを表示
                PrintClusterChain(
                    file,
                    fatOffset,
                   cluster);

                // 読み取り位置を元に戻す
                file.clear();
                file.seekg(currentPos);
            }

            //
            // サブディレクトリを再帰探索
            //
            if (IsDirectory(entry))
            {
                // "." と ".." は除外
                if (filename == "." ||
                    filename == "..")
                {
                    continue;
                }

                // Volume Label除外
                if (cluster == 0)
                {
                    continue;
                }

                subDirectories.push_back(
                    cluster);

            }

        }

		for (auto dirCluster : subDirectories)  // Loop through each subdirectory cluster and recursively read its contents
        {
            std::cout
                << std::string(depth * 2, ' ')
                << "[ENTER] Cluster "
                << dirCluster
                << std::endl;

            ReadDirectory(
                file,
                boot,
                fatOffset,
                dirCluster,
                depth + 1,
                option);
        }

        currentCluster =
            ReadFatEntry(
                file,
                fatOffset,
                currentCluster);
    }
}


int ReadBootSector()
{
    std::cout
        << "\n===== SHOW BOOT SECTOR ====="
        //       << fatOffset
        << std::endl;

    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));  // Read the boot sector into the structure

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }


    PrintBootSectorInfo(boot);  // Print the boot sector information

}

int ReadRootDirectory()
{
    std::cout
        << "\n===== SHOW ROOT DIRECTORY ====="
        //       << fatOffset
        << std::endl;

    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));  // Read the boot sector into the structure

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }

    uint64_t fatOffset =
        static_cast<uint64_t>(
            boot.reservedSectorCount)
        * boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

    DisplayOption option;
    option.showClusterChain = false;

    ReadDirectory(
        file,
        boot,
        fatOffset,
        boot.rootCluster,  // Read and print the root directory entries starting from the root cluster
		0,  // Depth for indentation
        option);

#ifdef TEST_DUMP
    uint64_t pos =
        ClusterToOffset(boot, 6);

    file.clear();
    file.seekg(pos);

    unsigned char buf[16];

    file.read(
        reinterpret_cast<char*>(buf),
        sizeof(buf));

    for (int i = 0; i < 16; i++)
    {
        printf("%02X ", buf[i]);
    }
    printf("\n");
#endif



}


int ReadRootDirectoryWithClusterChain()
{
    std::cout
        << "\n===== SHOW ROOT DIRECTORY AND CLUSTER CHAIN ====="
        //       << fatOffset
        << std::endl;

    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));  // Read the boot sector into the structure

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }

    uint64_t fatOffset =
        static_cast<uint64_t>(
            boot.reservedSectorCount)
        * boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

    DisplayOption option;
    option.showClusterChain = true;

    ReadDirectory(
        file,
        boot,
        fatOffset,
        boot.rootCluster,  // Read and print the root directory entries starting from the root cluster
		0,  // Depth for indentation
        option);

}


int ShowDumpFatRaw()
{
    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));  // Read the boot sector into the structure

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }

    uint64_t fatOffset =
        static_cast<uint64_t>(
            boot.reservedSectorCount)
        * boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

    int bytes;
    std::cout << "input display byte nums: " << std::endl;
    std::cin >> bytes;

    DumpFatRaw(
        file,
        fatOffset,
        bytes); // Dump the first 32 bytes of the FAT
}

int ShowDumpFatEntries()
{
    const char* drive = R"(\\.\D:)";

    std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

    if (!file)
    {
        std::cout << "Drive open failed." << std::endl;
        return 1;
    }

    FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));  // Read the boot sector into the structure

    if (!file)
    {
        std::cout << "Read failed." << std::endl;
        return 1;
    }

    uint64_t fatOffset =
        static_cast<uint64_t>(
            boot.reservedSectorCount)
        * boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

    int startCluster;
    int endCluster;
    std::cout << "input start cluster: " << std::endl;
    std::cin >> startCluster;
    std::cout << "input end cluster: " << std::endl;
    std::cin >> endCluster;
    DumpFatEntries(file, fatOffset, startCluster, endCluster); // Dump FAT entries from cluster 0 to 20
}




// ============================================================
// MBR Partition Entry
// ============================================================

struct MBRPartitionEntry
{
    uint8_t bootFlag;
    uint8_t partitionType;
    uint32_t startLBA;
    uint32_t sectorCount;
};


// ============================================================
// Read 32-bit Little Endian Value
// ============================================================

uint32_t ReadLE32(const uint8_t* data)
{
    return
        static_cast<uint32_t>(data[0]) |
        (static_cast<uint32_t>(data[1]) << 8) |
        (static_cast<uint32_t>(data[2]) << 16) |
        (static_cast<uint32_t>(data[3]) << 24);
}


// ============================================================
// Get Partition Type Name
// ============================================================

const char* GetPartitionTypeName(uint8_t type)
{
    switch (type)
    {
    case 0x00:
        return "Unused";

    case 0x01:
        return "FAT12";

    case 0x04:
        return "FAT16";

    case 0x06:
        return "FAT16";

    case 0x07:
        return "NTFS / exFAT";

    case 0x0B:
        return "FAT32";

    case 0x0C:
        return "FAT32 LBA";

    case 0x0E:
        return "FAT16 LBA";

    case 0x0F:
        return "Extended LBA";

    case 0x05:
        return "Extended";

    case 0x83:
        return "Linux";

    case 0xEE:
        return "GPT Protective MBR";

    default:
        return "Unknown";
    }
}


// ============================================================
// Parse MBR Partition Entry
// ============================================================

MBRPartitionEntry ParseMBRPartition(
    const uint8_t* data)
{
    MBRPartitionEntry entry{};

    entry.bootFlag = data[0];

    entry.partitionType = data[4];

    entry.startLBA = ReadLE32(data + 8);

    entry.sectorCount = ReadLE32(data + 12);

    return entry;
}


// ============================================================
// Print MBR Partition Entry
// ============================================================

void PrintMBRPartition(
    const MBRPartitionEntry& entry,
    int partitionNumber)
{
    std::cout
        << "\nPartition "
        << partitionNumber
        << std::endl;

    std::cout
        << " Boot Flag    : 0x"
        << std::hex
        << static_cast<int>(entry.bootFlag)
        << std::endl;

    std::cout
        << " Type         : 0x"
        << std::hex
        << static_cast<int>(entry.partitionType)
        << " ("
        << GetPartitionTypeName(entry.partitionType)
        << ")"
        << std::endl;

    std::cout
        << std::dec
        << " Start LBA    : "
        << entry.startLBA
        << std::endl;

    std::cout
        << " Sector Count : "
        << entry.sectorCount
        << std::endl;

    uint64_t sizeBytes =
        static_cast<uint64_t>(entry.sectorCount) * 512;

    std::cout
        << " Size (Bytes) : "
        << sizeBytes
        << std::endl;
}


// ============================================================
// Show Master Boot Record
// ============================================================

int ShowMasterBootRecord()
{
    std::cout
        << "\n===== MASTER BOOT RECORD =====\n";

    // Physical disk
    const char* drive = R"(\\.\PhysicalDrive1)";

    std::ifstream file(
        drive,
        std::ios::binary);

    if (!file)
    {
        std::cout
            << "Drive open failed."
            << std::endl;

        return 1;
    }

    // Read MBR
    uint8_t mbr[512] = {};

    file.read(
        reinterpret_cast<char*>(mbr),
        sizeof(mbr));

    if (!file)
    {
        std::cout
            << "MBR read failed."
            << std::endl;

        return 1;
    }

    // Check Boot Signature
    std::cout
        << "Boot Signature : "
        << std::hex
        << std::setw(2)
        << std::setfill('0')
        << static_cast<int>(mbr[510])
        << " "
        << std::setw(2)
        << static_cast<int>(mbr[511])
        << std::dec
        << std::endl;

    if (mbr[510] != 0x55 ||
        mbr[511] != 0xAA)
    {
        std::cout
            << "Invalid MBR signature."
            << std::endl;

        return 1;
    }

    // Partition Table
    constexpr int PARTITION_TABLE_OFFSET = 446;
    constexpr int PARTITION_ENTRY_SIZE = 16;
    constexpr int PARTITION_COUNT = 4;

    for (int i = 0; i < PARTITION_COUNT; i++)
    {
        int offset =
            PARTITION_TABLE_OFFSET +
            i * PARTITION_ENTRY_SIZE;

        MBRPartitionEntry entry =
            ParseMBRPartition(mbr + offset);

        PrintMBRPartition(
            entry,
            i + 1);
    }

    return 0;
}

// Main function to read the FAT32 boot sector and directory entries
int main()
{


    while (true) {
		std::cout
			<< "\n===== FAT32 Reader Menu =====\n"
			<< "1. Read Boot Sector\n"
			<< "2. Read Root Directory\n"
            << "3. Read Root Directory with cluster chain\n"
            << "4. DUMP FAT RAW\n"
            << "5. DUMP FAT ENTRIES\n"
            << "6. SHOW MASTER BOOT RECORD\n"
            << "0. Exit\n"
			<< "Select an option: ";
		int choice;
		std::cin >> choice;
		switch (choice)
		{
		case 1:
			ReadBootSector();
			break;
		case 2:
			ReadRootDirectory();
			break;
        case 3:
            ReadRootDirectoryWithClusterChain();
            break;        
        case 4:
            ShowDumpFatRaw();
            break;        
        case 5:
            ShowDumpFatEntries();
            break;
        case 6:
            ShowMasterBootRecord();
            break;
		case 0:
			return 0;
		default:
			std::cout << "Invalid option. Please try again." << std::endl;
			break;
		}

    }


#if 0
    std::cout
        << "\n===== DATA DIRECTORY =====\n";

    ReadDirectory(
        file,
        boot,
        fatOffset,
        189);

    std::cout
        << "\n===== PrintClusterChain =====\n";
    PrintClusterChain(
        file,
        fatOffset,
        6);

    std::cout << "\n===== FAT DUMP =====" << std::endl;

    for (uint32_t c = 180; c <= 210; c++)
    {
        uint32_t next =
            ReadFatEntry(
                file,
                fatOffset,
                c);

        std::cout
            << "FAT[" << c << "]="
            << next
            << std::endl;
    }

	DumpFatRaw(
		file,
		fatOffset,
		32); // Dump the first 32 bytes of the FAT

	DumpFatEntries(file, fatOffset, 0, 20); // Dump FAT entries from cluster 0 to 20
    DumpFatEntries(file, fatOffset, 180, 200);

#endif



    return 0;
}
