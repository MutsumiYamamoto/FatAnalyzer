#include "ExFatReadDirectoryClusters.h"
#include "FatReadBootSector.h"

#include <iostream>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <unordered_set>
#include <limits>
#include <cstring>
#include <array>

// ============================================================
// 指定位置から1セクタを読み込む
// ============================================================

static bool ReadSector(
    std::ifstream& file,
    uint64_t offset,
    uint64_t bytesPerSector,
    std::vector<uint8_t>& buffer)
{
    if (offset >
        static_cast<uint64_t>(
            std::numeric_limits<std::streamoff>::max()))
    {
        return false;
    }

    buffer.resize(static_cast<size_t>(bytesPerSector));

    file.clear();
    file.seekg(
        static_cast<std::streamoff>(offset),
        std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(buffer.data()),
        static_cast<std::streamsize>(buffer.size()));

    return static_cast<bool>(file);
}

// ============================================================
// FATエントリを読み込む
// ============================================================

static bool ReadNextCluster(
    std::ifstream& file,
    uint64_t fatOffset,
    uint64_t fatLengthBytes,
    uint64_t bytesPerSector,
    uint32_t cluster,
    uint32_t& nextCluster)
{
    uint64_t relativeOffset =
        static_cast<uint64_t>(cluster) * 4;

    if (relativeOffset > fatLengthBytes ||
        fatLengthBytes - relativeOffset < 4)
    {
        return false;
    }

    uint64_t position =
        fatOffset + relativeOffset;

    uint64_t sectorStart =
        (position / bytesPerSector) * bytesPerSector;

    size_t offsetInSector =
        static_cast<size_t>(position - sectorStart);

    std::vector<uint8_t> sector;

    if (!ReadSector(
        file,
        sectorStart,
        bytesPerSector,
        sector))
    {
        return false;
    }

    if (offsetInSector + 4 > sector.size())
        return false;

    // exFATのFATエントリはリトルエンディアン
    nextCluster =
        static_cast<uint32_t>(sector[offsetInSector]) |
        (static_cast<uint32_t>(sector[offsetInSector + 1]) << 8) |
        (static_cast<uint32_t>(sector[offsetInSector + 2]) << 16) |
        (static_cast<uint32_t>(sector[offsetInSector + 3]) << 24);

    return true;
}

// ============================================================
// STEP 7-1-1
// 指定サブディレクトリの全クラスタを読み込む
// ============================================================

bool ReadExFatDirectoryClusters(
    uint32_t startCluster,
    uint64_t dataLength,
    bool noFatChain,
    ExFatDirectoryData& result)
{
    // 古い読み込み結果を破棄
    result = ExFatDirectoryData{};

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary);

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return false;
    }

    exFATBootSector boot{};

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return false;
    }

    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ", 8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return false;
    }

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return false;
    }

    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    uint64_t fatOffset =
        static_cast<uint64_t>(boot.fatOffset)
        * bytesPerSector;

    uint64_t fatLengthBytes =
        static_cast<uint64_t>(boot.fatLength)
        * bytesPerSector;

    uint64_t maxClusterExclusive =
        static_cast<uint64_t>(boot.clusterCount) + 2;

    // 空ディレクトリなどでデータ長が0の場合
    if (dataLength == 0)
    {
        std::cout << "Directory data length is zero.\n";
        return false;
    }

    if (startCluster < 2 ||
        static_cast<uint64_t>(startCluster) >=
        maxClusterExclusive)
    {
        std::cout << "Invalid start cluster.\n";
        return false;
    }

    // 必要クラスタ数を切り上げ計算
    uint64_t requiredClusters =
        dataLength / bytesPerCluster +
        ((dataLength % bytesPerCluster) != 0 ? 1 : 0);

    if (requiredClusters > boot.clusterCount)
    {
        std::cout << "Directory exceeds cluster heap.\n";
        return false;
    }

    // 検証用ツールとしてメモリ使用量を制限
    constexpr uint64_t MAX_DIRECTORY_BYTES =
        64ULL * 1024 * 1024;

    if (dataLength > MAX_DIRECTORY_BYTES ||
        requiredClusters * bytesPerCluster >
        MAX_DIRECTORY_BYTES)
    {
        std::cout << "Directory exceeds 64 MiB limit.\n";
        return false;
    }

    if (clusterHeapOffset >= volumeBytes ||
        static_cast<uint64_t>(boot.clusterCount) >
        (volumeBytes - clusterHeapOffset) / bytesPerCluster)
    {
        std::cout << "Invalid cluster heap.\n";
        return false;
    }

    if (fatOffset >= volumeBytes ||
        fatLengthBytes > volumeBytes - fatOffset ||
        fatLengthBytes < maxClusterExclusive * 4)
    {
        std::cout << "Invalid FAT region.\n";
        return false;
    }

    result.bytesPerCluster = bytesPerCluster;
    result.clusterHeapOffset = clusterHeapOffset;
    result.dataLength = dataLength;

    result.buffer.reserve(
        static_cast<size_t>(dataLength));

    uint32_t currentCluster = startCluster;
    std::unordered_set<uint32_t> visited;

    for (uint64_t index = 0;
        index < requiredClusters;
        ++index)
    {
        if (currentCluster < 2 ||
            static_cast<uint64_t>(currentCluster) >=
            maxClusterExclusive)
        {
            std::cout << "Invalid directory cluster.\n";
            return false;
        }

        if (!visited.insert(currentCluster).second)
        {
            std::cout << "Directory FAT chain loop detected.\n";
            return false;
        }

        uint64_t dataOffset =
            clusterHeapOffset +
            (static_cast<uint64_t>(currentCluster) - 2)
            * bytesPerCluster;

        if (dataOffset >= volumeBytes ||
            bytesPerCluster > volumeBytes - dataOffset)
        {
            std::cout << "Directory cluster outside volume.\n";
            return false;
        }

        // Windowsのボリューム直接読み込みを考慮し、
        // クラスタ全体を読み込む
        std::vector<uint8_t> clusterBuffer(
            static_cast<size_t>(bytesPerCluster));

        file.clear();
        file.seekg(
            static_cast<std::streamoff>(dataOffset),
            std::ios::beg);

        if (!file)
        {
            std::cout << "Directory seek failed.\n";
            return false;
        }

        file.read(
            reinterpret_cast<char*>(clusterBuffer.data()),
            static_cast<std::streamsize>(clusterBuffer.size()));

        if (!file)
        {
            std::cout << "Directory read failed.\n";
            return false;
        }

        // 最終クラスタではDataLengthの残りだけ保存
        uint64_t remaining =
            dataLength - result.buffer.size();

        size_t copyBytes =
            static_cast<size_t>(
                std::min<uint64_t>(
                    remaining, bytesPerCluster));

        result.buffer.insert(
            result.buffer.end(),
            clusterBuffer.begin(),
            clusterBuffer.begin() + copyBytes);

        result.clusterChain.push_back(currentCluster);

        // 最終クラスタなら終了
        if (index + 1 == requiredClusters)
            break;

        if (noFatChain)
        {
            // 連続クラスタ
            ++currentCluster;
        }
        else
        {
            uint32_t nextCluster = 0;

            if (!ReadNextCluster(
                file,
                fatOffset,
                fatLengthBytes,
                bytesPerSector,
                currentCluster,
                nextCluster))
            {
                std::cout << "FAT read failed.\n";
                return false;
            }

            if (nextCluster >= 0xFFFFFFF8)
            {
                std::cout
                    << "FAT chain ended too early.\n";
                return false;
            }

            if (nextCluster < 2 ||
                static_cast<uint64_t>(nextCluster) >=
                maxClusterExclusive)
            {
                std::cout << "Invalid next cluster.\n";
                return false;
            }

            currentCluster = nextCluster;
        }
    }

    return true;
}

// ============================================================
// STEP 7-1-2
// メニュー19：読み込み結果を表示
// ============================================================

void ShowExFatSubDirectoryClusters()
{
    std::cout
        << "\n===== exFAT SUBDIRECTORY CLUSTER READ =====\n";

    uint32_t startCluster = 0;
    uint64_t dataLength = 0;
    int noFatChainInput = 0;

    std::cout << "Input start cluster: ";
    if (!(std::cin >> startCluster))
    {
        std::cout << "Invalid input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::cout << "Input data length: ";
    if (!(std::cin >> dataLength))
    {
        std::cout << "Invalid input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::cout << "No FAT Chain? (1=Yes, 0=No): ";
    if (!(std::cin >> noFatChainInput) ||
        (noFatChainInput != 0 && noFatChainInput != 1))
    {
        std::cout << "Invalid input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    ExFatDirectoryData result;

    if (!ReadExFatDirectoryClusters(
        startCluster,
        dataLength,
        noFatChainInput == 1,
        result))
    {
        std::cout << "Directory read failed.\n";
        return;
    }

    std::cout
        << "Start Cluster : " << startCluster << '\n'
        << "Data Length : " << result.dataLength << '\n'
        << "Total Clusters : " << result.clusterChain.size() << '\n'
        << "Read Bytes : " << result.buffer.size() << '\n';

    for (uint32_t cluster : result.clusterChain)
    {
        uint64_t offset =
            result.clusterHeapOffset +
            (static_cast<uint64_t>(cluster) - 2)
            * result.bytesPerCluster;

        std::cout
            << "Cluster : " << std::dec << cluster
            << " Offset : 0x"
            << std::hex << std::uppercase << offset
            << std::dec << '\n';
    }

    std::cout << "\nFirst 64 Bytes:\n";

    size_t count =
        std::min<size_t>(64, result.buffer.size());

    for (size_t i = 0; i < count; ++i)
    {
        if (i % 16 == 0)
            std::cout << '\n';

        std::cout
            << std::hex << std::uppercase
            << std::setw(2) << std::setfill('0')
            << static_cast<unsigned>(result.buffer[i])
            << ' ';
    }

    std::cout
        << std::dec << std::nouppercase
        << std::setfill(' ')
        << "\n\nDirectory read completed.\n";
}