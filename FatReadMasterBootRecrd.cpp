
#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

#include <cerrno>
#include <cstring>

#include "FatReadMasterBootRecord.h"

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