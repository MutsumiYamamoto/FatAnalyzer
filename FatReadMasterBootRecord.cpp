
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <vector>

#include "FatReadMasterBootRecord.h"
#include "DiskReader.h"

#include "HexDump.h"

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

    // ============================================================
    // STEP 8-4 : 共通DiskReaderを使用したMBR読み取り
    //
    // 既存のMBR解析処理は変更しない。
    // ============================================================

    // 解析対象の物理ディスク
    const char* drive = R"(\\.\PhysicalDrive1)";

    // 共通DiskReaderを作成
    DiskReader reader;

    // MBRは先頭512バイト
    constexpr uint32_t MBR_SECTOR_SIZE = 512;

    // 読み取り専用で物理ディスクを開く
    if (!reader.Open(
        drive,
        MBR_SECTOR_SIZE))
    {
        std::cout
            << "Drive open failed."
            << std::endl;

        return 1;
    }

    // MBR格納用バッファ
    uint8_t mbr[MBR_SECTOR_SIZE] = {};

    // ============================================================
    // 物理ディスク先頭セクターの事前読み取り
    //
    // 過去のUSB読み取り問題との切り分け用。
    // 既存のMBR解析処理は変更しない。
    // ============================================================

    std::vector<uint8_t> firstSector;

    if (!reader.ReadSector(
        0,
        firstSector))
    {
        std::cout
            << "Initial sector read failed: "
            << reader.GetLastError()
            << '\n';

        return 1;
    }




    // 物理ディスク先頭から512バイトを読み取る
    if (!reader.Read(
        0,
        mbr,
        sizeof(mbr)))
    {
        std::cout
            << "MBR read failed."
            << std::endl;

        return 1;
    }

    // ============================================================
    // STEP8 最終確認：MBRパーティションテーブルのRAW表示
    //
    // MBR内のオフセット446～509（64バイト）を表示する。
    // 読み取り処理・解析処理は変更しない。
    // ============================================================

    std::cout
        << "\n===== MBR PARTITION TABLE RAW =====\n";

    HexDump::Print(
        mbr + 446,
        64,
        446);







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