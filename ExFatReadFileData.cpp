#include "ExFatReadFileData.h"
#include "FatReadBootSector.h"

#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <iomanip>
#include <algorithm>
#include <limits>
#include <unordered_set>
#include <cstring>

// ============================================================
// exFAT FILE DATA DUMP
//
// NoFatChain = Yes : 連続クラスタとして読み出す
// NoFatChain = No  : FATチェーンをたどって読み出す
//
// FATチェーンの循環、不正クラスタ、途中終了を検出する。
// ============================================================

// ------------------------------------------------------------
// 16進数とASCIIでデータを表示する
// ------------------------------------------------------------

static void DumpExFatData(
    const uint8_t* buffer,
    size_t size,
    uint64_t offset)
{
    constexpr size_t BYTES_PER_LINE = 16;

    for (size_t pos = 0; pos < size; pos += BYTES_PER_LINE)
    {
        size_t count =
            std::min(BYTES_PER_LINE, size - pos);

        std::cout
            << std::hex
            << std::uppercase
            << std::setw(8)
            << std::setfill('0')
            << offset + pos
            << " : ";

        for (size_t i = 0; i < BYTES_PER_LINE; ++i)
        {
            if (i < count)
            {
                std::cout
                    << std::setw(2)
                    << static_cast<unsigned int>(
                        buffer[pos + i])
                    << ' ';
            }
            else
            {
                std::cout << "   ";
            }
        }

        std::cout << "|";

        for (size_t i = 0; i < count; ++i)
        {
            uint8_t c = buffer[pos + i];

            if (c >= 0x20 && c <= 0x7E)
                std::cout << static_cast<char>(c);
            else
                std::cout << '.';
        }

        std::cout << "|\n";
    }

    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}

// ------------------------------------------------------------
// FATエントリを読み込む
// ------------------------------------------------------------

static bool ReadExFatNextCluster(
    std::ifstream& file,
    uint64_t fatOffset,
    uint64_t fatLengthBytes,
    uint32_t cluster,
    uint32_t& nextCluster)
{
    uint64_t entryOffset =
        static_cast<uint64_t>(cluster) * 4;

    if (entryOffset > fatLengthBytes ||
        fatLengthBytes - entryOffset < 4)
    {
        return false;
    }

    uint64_t position =
        fatOffset + entryOffset;

    uint8_t entry[4]{};

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(position),
        std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(entry),
        sizeof(entry));

    if (!file)
        return false;

    // exFATのFATエントリはリトルエンディアン
    nextCluster =
        static_cast<uint32_t>(entry[0]) |
        (static_cast<uint32_t>(entry[1]) << 8) |
        (static_cast<uint32_t>(entry[2]) << 16) |
        (static_cast<uint32_t>(entry[3]) << 24);

    return true;
}

// ------------------------------------------------------------
// メイン処理
// ------------------------------------------------------------

void ShowExFatDumpFileData()
{
    std::cout
        << "\n===== exFAT FILE DATA DUMP =====\n";

    uint32_t startCluster = 0;
    uint64_t fileSize = 0;
    int noFatChainInput = 0;

    std::cout << "Input start cluster: ";

    if (!(std::cin >> startCluster))
    {
        std::cout << "Invalid cluster input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::cout << "Input file size: ";

    if (!(std::cin >> fileSize))
    {
        std::cout << "Invalid file size input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::cout
        << "No FAT Chain? (1=Yes, 0=No): ";

    if (!(std::cin >> noFatChainInput) ||
        (noFatChainInput != 0 && noFatChainInput != 1))
    {
        std::cout << "Invalid No FAT Chain input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    bool noFatChain = (noFatChainInput == 1);

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary);

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    exFATBootSector boot{};

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // Boot Sectorの基本パラメータを確認する
    if (std::memcmp(boot.fileSystemName, "EXFAT   ", 8) != 0 ||
        boot.bootSectorSignature != 0xAA55 ||
        boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return;
    }

    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // FAT領域の開始位置と長さ
    uint64_t fatOffset =
        static_cast<uint64_t>(boot.fatOffset)
        * bytesPerSector;

    uint64_t fatLengthBytes =
        static_cast<uint64_t>(boot.fatLength)
        * bytesPerSector;

    // クラスタ番号の有効範囲
    uint64_t maxClusterExclusive =
        static_cast<uint64_t>(boot.clusterCount) + 2;

    if (startCluster < 2 ||
        static_cast<uint64_t>(startCluster) >=
        maxClusterExclusive)
    {
        std::cout << "Invalid start cluster.\n";
        return;
    }

    if (fileSize == 0)
    {
        std::cout << "File size is zero.\n";
        return;
    }

    // ファイルに必要なクラスタ数
    uint64_t requiredClusters =
        fileSize / bytesPerCluster +
        ((fileSize % bytesPerCluster) != 0 ? 1 : 0);

    // FAT領域がボリューム内にあるか確認する
    if (fatOffset >= volumeBytes ||
        fatLengthBytes > volumeBytes - fatOffset ||
        fatLengthBytes < maxClusterExclusive * 4)
    {
        std::cout << "Invalid FAT region.\n";
        return;
    }

    if (requiredClusters > boot.clusterCount)
    {
        std::cout << "File size exceeds cluster heap.\n";
        return;
    }

    if (noFatChain &&
        requiredClusters >
        maxClusterExclusive - startCluster)
    {
        std::cout << "File exceeds cluster heap.\n";
        return;
    }

    std::cout
        << "Start Cluster : " << startCluster << '\n'
        << "File Size : " << fileSize << '\n'
        << "Bytes/Cluster : " << bytesPerCluster << '\n'
        << "No FAT Chain : "
        << (noFatChain ? "Yes" : "No") << '\n';

    std::cout
        << "\n===== DUMP FILE DATA =====\n";

    uint32_t currentCluster = startCluster;
    uint64_t remainingBytes = fileSize;

    std::unordered_set<uint32_t> visitedClusters;

    constexpr size_t BUFFER_SIZE = 4096;
    std::vector<uint8_t> buffer(BUFFER_SIZE);

    // 必要なクラスタ数だけ処理する
    for (uint64_t clusterIndex = 0;
        clusterIndex < requiredClusters;
        ++clusterIndex)
    {
        // FATチェーン使用時は循環を検出する
        if (!noFatChain)
        {
            if (!visitedClusters.insert(currentCluster).second)
            {
                std::cout << "FAT chain loop detected.\n";
                return;
            }
        }

        // クラスタの開始位置を計算する
        uint64_t dataOffset =
            clusterHeapOffset +
            (static_cast<uint64_t>(currentCluster) - 2)
            * bytesPerCluster;

        uint64_t bytesToRead =
            std::min<uint64_t>(
                remainingBytes,
                bytesPerCluster);

        if (dataOffset >= volumeBytes ||
            bytesToRead > volumeBytes - dataOffset)
        {
            std::cout << "Cluster outside volume.\n";
            return;
        }

        std::cout
            << "\nCluster : " << currentCluster
            << " Offset : 0x"
            << std::hex << std::uppercase
            << dataOffset
            << std::dec << '\n';

        file.clear();

        file.seekg(
            static_cast<std::streamoff>(dataOffset),
            std::ios::beg);

        if (!file)
        {
            std::cout << "Cluster seek failed.\n";
            return;
        }

        uint64_t clusterRemaining = bytesToRead;
        uint64_t currentOffset = dataOffset;

        while (clusterRemaining > 0)
        {
            size_t chunkSize =
                static_cast<size_t>(
                    std::min<uint64_t>(
                        clusterRemaining,
                        BUFFER_SIZE));

            file.read(
                reinterpret_cast<char*>(buffer.data()),
                static_cast<std::streamsize>(chunkSize));

            if (!file)
            {
                std::cout << "File data read failed.\n";
                return;
            }

            DumpExFatData(
                buffer.data(),
                chunkSize,
                currentOffset);

            currentOffset += chunkSize;
            clusterRemaining -= chunkSize;
        }

        remainingBytes -= bytesToRead;

        if (remainingBytes == 0)
            break;

        if (noFatChain)
        {
            // 連続クラスタなので番号を1増やす
            ++currentCluster;
        }
        else
        {
            uint32_t nextCluster = 0;

            if (!ReadExFatNextCluster(
                file,
                fatOffset,
                fatLengthBytes,
                currentCluster,
                nextCluster))
            {
                std::cout << "FAT read failed.\n";
                return;
            }

            if (nextCluster >= 0xFFFFFFF8)
            {
                std::cout
                    << "FAT chain ended before file data.\n";
                return;
            }

            if (nextCluster < 2 ||
                static_cast<uint64_t>(nextCluster) >=
                maxClusterExclusive)
            {
                std::cout
                    << "Invalid FAT cluster: 0x"
                    << std::hex << nextCluster
                    << std::dec << '\n';
                return;
            }

            currentCluster = nextCluster;
        }
    }

    std::cout
        << "\nFile data dump completed.\n";

    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}