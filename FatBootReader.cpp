#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>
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
        GetClusterNumber(entry);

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
    // 現在位置を保存
    std::streampos currentPos =
        file.tellg();

    uint64_t pos =
        fatOffset +
        static_cast<uint64_t>(cluster) * 4;

    file.clear();
    file.seekg(pos);

    uint32_t value = 0;

    file.read(
        reinterpret_cast<char*>(&value),
        sizeof(value));

    // 読み取り位置を元に戻す
    file.clear();
    file.seekg(currentPos);

#if 0
    std::cout
        << "FAT[" << cluster << "]"
        << " Pos=" << pos
        << " Raw=0x"
        << std::hex
        << value
        << std::dec
        << std::endl;
#endif
    return value & 0x0FFFFFFF;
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
    std::ifstream& file,
    const FAT32BootSector& boot,
    uint64_t fatOffset,
    uint32_t startCluster,
    int depth = 0)
{
    std::set<uint32_t> visitedClusters;

    uint32_t currentCluster =
        startCluster;

    while (!IsEndOfChain(
        currentCluster))
    {
        if (visitedClusters.count(currentCluster))
        {
            std::cout
                << "Loop detected Cluster="
                << currentCluster
                << std::endl;
            break;
        }

        visitedClusters.insert(currentCluster);

        uint64_t offset =
            ClusterToOffset(
                boot,
                currentCluster);

        file.clear();
        file.seekg(offset);

        if (!file)
        {
            return;
        }

        size_t bytesPerCluster =
            boot.bytesPerSector *
            boot.sectorsPerCluster;

        size_t entryCount =
            bytesPerCluster /
            sizeof(DirectoryEntry);

        std::vector<uint32_t> subDirectories;

        for (size_t i = 0;
            i < entryCount;
            i++)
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
                CreateShortName(entry);

            uint32_t cluster =
                GetClusterNumber(entry);

            //
            // インデント表示
            //
            for (int d = 0; d < depth; d++)
            {
                std::cout << "  ";
            }

            PrintDirectoryEntry(entry);

#if 0
			// ファイルの場合はクラスタチェーンを表示は一旦コメントアウト
            if (!IsDirectory(entry) &&
                cluster != 0)
            {

                for (int d = 0; d < depth + 1; d++)
                {
                    std::cout << " 　";
                }

                std::cout
                    << "Chain : ";

                PrintClusterChain(
                    file,
                    fatOffset,
                    cluster);
            }
#endif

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

        for (auto dirCluster : subDirectories)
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
                depth + 1);
        }

        currentCluster =
            ReadFatEntry(
                file,
                fatOffset,
                currentCluster);
    }
}




// Main function to read the FAT32 boot sector and directory entries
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
        << "\n===== Bios Parameter Block =====\n";
    PrintBootSectorInfo(boot);  // Print the boot sector information


	uint64_t fatOffset =
		static_cast<uint64_t>(
            boot.reservedSectorCount)
        * boot.bytesPerSector;

	ReadDirectory(
		file,
		boot,
		fatOffset,
		boot.rootCluster);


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
#endif





    return 0;
}
