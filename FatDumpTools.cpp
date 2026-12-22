

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <string>

#include <vector>

#include "DiskReader.h"
#include "HexDump.h"


#include "FatDumpTools.h"
#include "FatReadBootSector.h"
#include "FatReadFatEntry.h"



// ============================================================
// STEP 8-3 : FAT32 HEX DUMP共通化
//
// DiskReader : セクター境界を考慮して読み取る
// HexDump    : HEX・ASCII表示を共通化する
//
// FAT32の既存メニューからの呼び出し形式は維持する。
// ============================================================

bool DumpFatRaw(
    std::ifstream& file,
    uint64_t fatOffset,
    size_t bytesToDump)
{
    std::cout
        << "\n===== DUMP FAT RAW =====\n";

    if (bytesToDump == 0)
    {
        std::cout << "No data to dump.\n";
        return false;
    }

    // FAT32 Boot Sectorを読み取り、セクターサイズを取得
    FAT32BootSector boot{};

    file.clear();
    file.seekg(0, std::ios::beg);

    if (!file)
    {
        std::cout << "Boot Sector seek failed.\n";
        return false;
    }

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return false;
    }

    uint32_t bytesPerSector = boot.bytesPerSector;

    if (bytesPerSector < 512 ||
        bytesPerSector > 4096 ||
        (bytesPerSector &
            (bytesPerSector - 1)) != 0)
    {
        std::cout << "Invalid sector size.\n";
        return false;
    }

    // 共通DiskReaderを使用する
    DiskReader reader;

    if (!reader.Open(
        R"(\\.\D:)",
        bytesPerSector))
    {
        std::cout
            << "DiskReader error: "
            << reader.GetLastError()
            << '\n';

        return false;
    }

    // 大量メモリ確保を避けるため4096バイト単位で処理
    constexpr size_t BUFFER_SIZE = 4096;

    std::vector<uint8_t> buffer(BUFFER_SIZE);

    uint64_t currentOffset = fatOffset;
    size_t remaining = bytesToDump;

    while (remaining > 0)
    {
        size_t chunkSize =
            (remaining < BUFFER_SIZE)
            ? remaining
            : BUFFER_SIZE;

        if (!reader.Read(
            currentOffset,
            buffer.data(),
            chunkSize))
        {
            std::cout
                << "DiskReader error: "
                << reader.GetLastError()
                << '\n';

            return false;
        }

        // 共通HEX DUMP
        HexDump::Print(
            buffer.data(),
            chunkSize,
            currentOffset);

        currentOffset += chunkSize;
        remaining -= chunkSize;
    }

    std::cout << "\nDump completed.\n";

    return true;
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
		* boot.bytesPerSector;

	uint64_t startAddress;
	size_t bytes;

	std::cout << "FAT start address : 0x"
		<< std::hex << fatOffset << std::dec
		<< std::endl;

	std::cout << "input start address (HEX): ";
	if (!(std::cin >> std::hex >> startAddress))
	{
		std::cout << "Invalid address." << std::endl;
		return 1;
	}

	std::cout << "input display byte nums (DEC): ";
	if (!(std::cin >> std::dec >> bytes))
	{
		std::cout << "Invalid byte count." << std::endl;
		return 1;
	}

    if (!DumpFatRaw(
        file,
        startAddress,
        bytes))
    {
        std::cout << "FAT RAW dump failed.\n";
        return 1;
    }

    return 0;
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
			<< " pos : "
			<< fatOffset + c * 4
			<< std::endl;
	}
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

	return 0;
}


int ShowDumpFileData()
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
        std::cout << "Read boot sector failed." << std::endl;
        return 1;
    }

    // FAT start offset
    uint64_t fatOffset =
        static_cast<uint64_t>(boot.reservedSectorCount)
        * boot.bytesPerSector;

    // Data area start offset
    uint64_t dataOffset =
        (static_cast<uint64_t>(boot.reservedSectorCount)
            + static_cast<uint64_t>(boot.numFATs)
            * boot.fatSize32)
        * boot.bytesPerSector;

    // Cluster size
    uint64_t clusterSize =
        static_cast<uint64_t>(boot.sectorsPerCluster)
        * boot.bytesPerSector;

    uint32_t startCluster;
    uint64_t fileSize;

    std::cout << "Input start cluster: ";
    if (!(std::cin >> startCluster))
    {
        std::cout << "Invalid cluster." << std::endl;
        return 1;
    }

    std::cout << "Input file size: ";
    if (!(std::cin >> fileSize))
    {
        std::cout << "Invalid file size." << std::endl;
        return 1;
    }

    if (boot.bytesPerSector == 0 ||
        boot.sectorsPerCluster == 0 ||
        boot.numFATs == 0 ||
        boot.fatSize32 == 0 ||
        clusterSize == 0)
    {
        std::cout << "Invalid BPB." << std::endl;
        return 1;
    }

    if (fileSize == 0)
    {
        std::cout << "Empty file." << std::endl;
        return 0;
    }

    if (startCluster < 2)
    {
        std::cout << "Invalid start cluster." << std::endl;
        return 1;
    }

    uint64_t dataSectors =
        static_cast<uint64_t>(boot.totalSectors32)
        - (static_cast<uint64_t>(boot.reservedSectorCount)
            + static_cast<uint64_t>(boot.numFATs) * boot.fatSize32);

    uint64_t clusterCount =
        dataSectors / boot.sectorsPerCluster;

    if (startCluster >= clusterCount + 2)
    {
        std::cout << "Start cluster out of range." << std::endl;
        return 1;
    }

    std::set<uint32_t> visited;

    uint32_t cluster = startCluster;
    uint64_t remaining = fileSize;

    std::cout << "\n===== DUMP FILE DATA =====" << std::endl;

    while (remaining > 0)
    {
        if (cluster < 2 || cluster >= clusterCount + 2)
        {
            std::cout << "Cluster out of range." << std::endl;
            return 1;
        }

        if (!visited.insert(cluster).second)
        {
            std::cout << "Cluster chain loop detected." << std::endl;
            return 1;
        }

        uint64_t offset =
            dataOffset
            + (static_cast<uint64_t>(cluster) - 2)
            * clusterSize;

        size_t bytesToDump =
            static_cast<size_t>(
                (remaining < clusterSize)
                ? remaining : clusterSize);

        std::cout << "\nCluster: " << cluster
            << " Offset: 0x"
            << std::hex << offset << std::dec
            << std::endl;

        // Existing RAW dump function
        if (!DumpFatRaw(
            file,
            offset,
            bytesToDump))
        {
            std::cout
                << "File data read failed."
                << std::endl;

            return 1;
        }

        remaining -= bytesToDump;

        if (remaining == 0)
        {
            break;
        }

        // Read next cluster from FAT
        uint32_t nextCluster =
            ReadFatEntry(file, fatOffset, cluster) & 0x0FFFFFFF;

        if (!file)
        {
            std::cout << "FAT read failed." << std::endl;
            return 1;
        }

        if (nextCluster >= 0x0FFFFFF8)
        {
            std::cout << "Unexpected end of cluster chain."
                << std::endl;
            return 1;
        }

        if (nextCluster == 0 ||
            nextCluster == 1 ||
            nextCluster == 0x0FFFFFF7 ||
            (nextCluster >= 0x0FFFFFF0 &&
                nextCluster <= 0x0FFFFFF6))
        {
            std::cout << "Invalid FAT entry." << std::endl;
            return 1;
        }

        cluster = nextCluster;
    }

    std::cout << "\nDump completed." << std::endl;

    return 0;
}

