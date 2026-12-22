#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>

#include "ExFatReadFatEntry.h"
#include "FatReadBootSector.h"

// 解析対象ドライブ
static constexpr const char* DRIVE_PATH = R"(\\.\D:)";

// exFAT FAT情報
struct ExFatInfo
{
    uint64_t fatOffset;
    uint64_t fatLength;
    uint32_t clusterCount;
    uint32_t bytesPerSector;
};

// exFAT Boot Sectorを読み取り、FAT情報を取得
static bool GetExFatInfo(
    std::ifstream& file,
    ExFatInfo& info)
{
    exFATBootSector boot{};

    file.clear();
    file.seekg(0, std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
        return false;

    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0)
    {
        std::cout << "Not an exFAT volume.\n";
        return false;
    }

    if (boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid Boot Sector signature.\n";
        return false;
    }

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.fatLength == 0 ||
        boot.clusterCount == 0 ||
        boot.numberOfFats < 1 ||
        boot.numberOfFats > 2)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return false;
    }

    info.bytesPerSector =
        1U << boot.bytesPerSectorShift;

    info.fatOffset =
        static_cast<uint64_t>(boot.fatOffset)
        * info.bytesPerSector;

    info.fatLength =
        static_cast<uint64_t>(boot.fatLength)
        * info.bytesPerSector;

    info.clusterCount = boot.clusterCount;

    // FATには予約エントリ0,1も含まれる
    uint64_t requiredBytes =
        (static_cast<uint64_t>(info.clusterCount) + 2) * 4;

    if (requiredBytes > info.fatLength)
    {
        std::cout << "FAT area is too small.\n";
        return false;
    }

    return true;
}

// 指定クラスタのFATエントリを読み取る
// ============================================================
// STEP 8-7 : exFAT FATエントリ読み取り共通化
//
// 既存の関数名・引数は維持する。
// Boot SectorからFAT領域長を取得し、
// 共通ReadExFatFatEntryCommon()へ処理を委譲する。
//
// FAT領域先頭の先行読み取りは共通関数側で実施する。
// ============================================================

bool ReadExFatEntry(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t cluster,
    uint32_t& value)
{
    value = 0;

    // --------------------------------------------------------
    // 1. Boot Sectorを読み込む
    // --------------------------------------------------------

    exFATBootSector boot{};

    file.clear();

    file.seekg(
        0,
        std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot));

    if (!file)
        return false;

    // --------------------------------------------------------
    // 2. Boot Sectorの基本情報を確認する
    // --------------------------------------------------------

    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55 ||
        boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.fatLength == 0)
    {
        return false;
    }

    // --------------------------------------------------------
    // 3. FAT領域長を計算する
    // --------------------------------------------------------

    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    uint64_t fatLengthBytes =
        static_cast<uint64_t>(boot.fatLength)
        * bytesPerSector;

    // --------------------------------------------------------
    // 4. 共通FAT読み取り関数へ委譲する
    // --------------------------------------------------------

    return ReadExFatFatEntryCommon(
        file,
        fatOffset,
        fatLengthBytes,
        cluster,
        value);
}
// ============================================================
// STEP 8-7 : exFAT FATエントリ共通読み取り
//
// 既存のReadExFatEntry()で正常動作している
// FAT領域先頭の先行読み取りを維持する。
// ============================================================

bool ReadExFatFatEntryCommon(
    std::ifstream& file,
    uint64_t fatOffset,
    uint64_t fatLengthBytes,
    uint32_t cluster,
    uint32_t& value)
{
    value = 0;

    // FATエントリは4バイト
    uint64_t entryOffset =
        static_cast<uint64_t>(cluster) * 4;

    // FAT領域の範囲確認
    if (entryOffset > fatLengthBytes ||
        fatLengthBytes - entryOffset < 4)
    {
        return false;
    }

    // --------------------------------------------------------
    // 1. FAT領域先頭の先行読み取り
    // --------------------------------------------------------

    uint32_t dummy = 0;

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(fatOffset),
        std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(&dummy),
        sizeof(dummy));

    if (!file)
        return false;

    // --------------------------------------------------------
    // 2. 対象FATエントリを読み取る
    // --------------------------------------------------------

    uint64_t position =
        fatOffset + entryOffset;

    uint8_t bytes[4]{};

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(position),
        std::ios::beg);

    if (!file)
        return false;

    file.read(
        reinterpret_cast<char*>(bytes),
        sizeof(bytes));

    if (!file)
        return false;

    // --------------------------------------------------------
    // 3. リトルエンディアンから32ビット値へ変換
    // --------------------------------------------------------

    value =
        static_cast<uint32_t>(bytes[0]) |
        (static_cast<uint32_t>(bytes[1]) << 8) |
        (static_cast<uint32_t>(bytes[2]) << 16) |
        (static_cast<uint32_t>(bytes[3]) << 24);

    return true;
}

// exFAT FAT Entries表示
void ShowExFatDumpFatEntries()
{
    std::cout << "\n===== exFAT FAT ENTRIES =====\n";

    std::ifstream file(
        DRIVE_PATH,
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    ExFatInfo info{};

    if (!GetExFatInfo(file, info))
        return;

    uint32_t startCluster;
    uint32_t count;

    std::cout << "Start FAT entry number: ";
    if (!(std::cin >> startCluster))
        return;

    std::cout << "Number of entries: ";
    if (!(std::cin >> count))
        return;

    if (startCluster >=
        static_cast<uint64_t>(info.clusterCount) + 2)
    {
        std::cout << "Invalid FAT entry number.\n";
        return;
    }

    uint64_t end =
        std::min(
            static_cast<uint64_t>(startCluster) + count,
            static_cast<uint64_t>(info.clusterCount) + 2
        );

    for (uint64_t cluster = startCluster;
        cluster < end;
        ++cluster)
    {
        uint32_t value;

        if (!ReadExFatEntry(
            file,
            info.fatOffset,
            static_cast<uint32_t>(cluster),
            value))
        {
            std::cout << "FAT read failed.\n";
            break;
        }

        std::cout
            << "FAT[" << std::dec << cluster << "] = 0x"
            << std::hex << value
            << std::dec << '\n';
    }
}

// exFAT FAT RAW DUMP
void ShowExFatDumpFatRaw()
{
    std::cout << "\n===== exFAT FAT RAW DUMP =====\n";

    std::ifstream file(
        DRIVE_PATH,
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    ExFatInfo info{};

    if (!GetExFatInfo(file, info))
        return;

    uint64_t offset;
    uint64_t bytesToDump;

    std::cout << "Offset within FAT (bytes): ";
    if (!(std::cin >> offset))
        return;

    std::cout << "Number of bytes: ";
    if (!(std::cin >> bytesToDump))
        return;

    if (offset >= info.fatLength)
    {
        std::cout << "Offset outside FAT.\n";
        return;
    }

    bytesToDump =
        std::min(bytesToDump, info.fatLength - offset);

    // 1回の表示を最大4096バイトに制限
    bytesToDump = std::min<uint64_t>(bytesToDump, 4096);

    uint64_t absoluteOffset = info.fatOffset + offset;

    file.clear();
    file.seekg(
        static_cast<std::streamoff>(absoluteOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Seek failed.\n";
        return;
    }

    for (uint64_t i = 0; i < bytesToDump; i += 16)
    {
        unsigned char buffer[16]{};

        size_t lineSize =
            static_cast<size_t>(
                std::min<uint64_t>(16, bytesToDump - i)
                );

        file.read(
            reinterpret_cast<char*>(buffer),
            lineSize
        );

        if (!file)
        {
            std::cout << "\nRead failed.\n";
            break;
        }

        std::cout
            << std::hex
            << std::setw(12)
            << std::setfill('0')
            << absoluteOffset + i
            << " : ";

        for (size_t j = 0; j < 16; ++j)
        {
            if (j < lineSize)
            {
                std::cout
                    << std::setw(2)
                    << static_cast<unsigned>(buffer[j])
                    << ' ';
            }
            else
            {
                std::cout << "   ";
            }
        }

        std::cout << " |";

        for (size_t j = 0; j < lineSize; ++j)
        {
            unsigned char c = buffer[j];

            std::cout
                << ((c >= 0x20 && c <= 0x7E)
                    ? static_cast<char>(c)
                    : '.');
        }

        std::cout << "|\n";
    }

    std::cout << std::dec << std::setfill(' ');
}

// exFAT FATクラスタチェーン表示
void ShowExFatClusterChain()
{
    std::cout << "\n===== exFAT CLUSTER CHAIN =====\n";

    std::ifstream file(
        DRIVE_PATH,
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    ExFatInfo info{};

    if (!GetExFatInfo(file, info))
        return;

    uint32_t cluster;

    std::cout << "Start cluster: ";
    if (!(std::cin >> cluster))
        return;

    if (cluster < 2 ||
        static_cast<uint64_t>(cluster) >=
        static_cast<uint64_t>(info.clusterCount) + 2)
    {
        std::cout << "Invalid start cluster.\n";
        return;
    }

    std::set<uint32_t> visited;

    while (true)
    {
        if (cluster < 2 ||
            static_cast<uint64_t>(cluster) >=
            static_cast<uint64_t>(info.clusterCount) + 2)
        {
            std::cout << "Invalid cluster number.\n";
            break;
        }

        if (!visited.insert(cluster).second)
        {
            std::cout << "Circular FAT chain detected.\n";
            break;
        }

        uint32_t next;

#if 0
        // 読み込み前の状態を表示
        std::cout
            << "[DEBUG BEFORE] "
            << "cluster=" << std::dec << cluster
            << " fatOffset=" << info.fatOffset
            << " pos=" << info.fatOffset
            + static_cast<uint64_t>(cluster) * 4
            << " good=" << file.good()
            << " fail=" << file.fail()
            << " bad=" << file.bad()
            << " eof=" << file.eof()
            << '\n';
#endif


        if (!ReadExFatEntry(
            file,
            info.fatOffset,
            cluster,
            next))
        {
            std::cout << "FAT read failed.\n";
            break;
        }

        std::cout
            << std::dec << cluster
            << " -> 0x"
            << std::hex << next
            << std::dec << '\n';

        // exFATのEOFマーカー
        if (next == 0xFFFFFFFF)
        {
            std::cout << "End of chain.\n";
            break;
        }

        if (next == 0)
        {
            std::cout << "Free cluster encountered.\n";
            break;
        }

        if (next == 0xFFFFFFF7)
        {
            std::cout << "Bad cluster encountered.\n";
            break;
        }

        if (next >= 0xFFFFFFF8)
        {
            std::cout << "Reserved/end marker encountered.\n";
            break;
        }

        cluster = next;
    }
}