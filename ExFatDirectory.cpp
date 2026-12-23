#include <iostream>
#include <fstream>
#include <iomanip>
#include <vector>
#include <cstdint>
#include <cstring>
#include <limits>

#include <string>
#include <string_view>
#include <algorithm>

#include "FatReadBootSector.h"
#include "ExFatDirectoryEntry.h"
#include "ExFatDirectory.h"
#include "ExFatReadRootDirectory.h"
#include "ExFatString.h"
#include "ExFatEntryParser.h"




// ============================================================
// STEP 6-3
// ディレクトリバッファ内の位置から
// 実際のボリューム内バイト位置を計算する
//
// bufferOffset : 連結バッファ内の位置
// clusterChain : Root Directoryのクラスタ番号一覧
// bytesPerCluster : 1クラスタのバイト数
// clusterHeapOffset : Cluster Heapの開始バイト位置
// ============================================================

static uint64_t GetExFatDirectoryEntryOffset(
    size_t bufferOffset,
    const std::vector<uint32_t>& clusterChain,
    uint64_t bytesPerCluster,
    uint64_t clusterHeapOffset)
{
    // ゼロ除算を防止する
    if (bytesPerCluster == 0)
    {
        return UINT64_MAX;
    }

    // バッファ内の何番目のクラスタかを計算
    size_t clusterIndex =
        static_cast<size_t>(
            bufferOffset / bytesPerCluster
            );

    // クラスタ内の相対位置
    uint64_t offsetInCluster =
        bufferOffset % bytesPerCluster;

    // 範囲外アクセスを防止する
    if (bytesPerCluster == 0 ||
        clusterIndex >= clusterChain.size())
    {
        return UINT64_MAX;
    }

    // 実際のクラスタ番号を取得する
    uint32_t clusterNumber =
        clusterChain[clusterIndex];

    // クラスタ2がCluster Heapの先頭に対応する
    //
    // PhysicalOffset =
    // ClusterHeapOffset +
    // (ClusterNumber - 2) * BytesPerCluster +
    // OffsetInCluster
    //
    uint64_t physicalOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(clusterNumber) - 2)
        * bytesPerCluster +
        offsetInCluster;

    return physicalOffset;
}

// ============================================================
// exFAT File Directory Entry（0x85）を検索して表示する
// ============================================================

void ShowExFatFileDirectoryEntries()
{
    std::cout
        << "\n===== exFAT FILE DIRECTORY ENTRIES =====\n";

    // --------------------------------------------------------
    // 1. exFATボリュームを開く
    // --------------------------------------------------------

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 2. Boot Sectorを読み込む
    // --------------------------------------------------------

    exFATBootSector boot{};

    file.seekg(0, std::ios::beg);

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // exFAT識別文字列とBoot Sector署名を確認
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return;
    }

    // --------------------------------------------------------
    // 3. セクタサイズ・クラスタサイズを計算する
    // --------------------------------------------------------

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // ボリューム全体のバイト数
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // --------------------------------------------------------
    // 4. Root Directoryの開始位置を計算する
    // --------------------------------------------------------

    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // 有効クラスタ番号は2～ClusterCount+1
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // Root Directoryの開始位置
    //
    // RootOffset =
    //   ClusterHeapOffset * BytesPerSector
    //   + (RootCluster - 2) * BytesPerCluster
    //
    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // Root Directoryがボリューム内にあるか確認
    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // --------------------------------------------------------
    // 5. Root Directoryの全クラスタを読み込む
    // STEP 6-5
    // --------------------------------------------------------

    // Root Directory全体のデータを格納する
    std::vector<uint8_t> directoryBuffer;

    // Root Directoryを構成するクラスタ番号を格納する
    std::vector<uint32_t> clusterChain;

    // STEP 6-2で作成した共通読み込み関数を使用する
    if (!ReadExFatRootDirectoryClusters(
        directoryBuffer,
        clusterChain))
    {
        std::cout
            << "Root Directory read failed.\n";
        return;
    }

    // 読み込み結果を確認する
    if (directoryBuffer.empty() ||
        clusterChain.empty())
    {
        std::cout
            << "Root Directory is empty.\n";
        return;
    }

    // ========================================================
    // STEP 8-7 : File Directory Entry共通解析
    // ========================================================

    // 共通パーサーでエントリセットを解析する
    std::vector<ExFatParsedEntry> parsedEntries;

    if (!ParseExFatEntrySets(
        directoryBuffer,
        parsedEntries))
    {
        std::cout
            << "Directory entry parse failed.\n";
        return;
    }

    // 共通パーサーの解析結果を表示する
    for (const auto& parsed : parsedEntries)
    {
        size_t offset = parsed.bufferOffset;

        // File Directory Entryの範囲を確認する
        if (offset > directoryBuffer.size() ||
            sizeof(ExFatFileDirectoryEntry) >
            directoryBuffer.size() - offset)
        {
            std::cout
                << "Invalid File Directory Entry offset.\n";
            return;
        }

        // 詳細表示に必要な元のエントリを取得する
        ExFatFileDirectoryEntry entry{};

        std::memcpy(
            &entry,
            directoryBuffer.data() + offset,
            sizeof(entry));

        // ファイル属性を判定する
        bool isReadOnly =
            (parsed.fileAttributes & EXFAT_ATTR_READ_ONLY) != 0;

        bool isHidden =
            (parsed.fileAttributes & EXFAT_ATTR_HIDDEN) != 0;

        bool isSystem =
            (parsed.fileAttributes & EXFAT_ATTR_SYSTEM) != 0;

        bool isArchive =
            (parsed.fileAttributes & EXFAT_ATTR_ARCHIVE) != 0;

        // 物理オフセットを計算する
        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset);

        if (entryOffset == UINT64_MAX)
        {
            std::cout
                << "Invalid File Directory Entry offset.\n";
            return;
        }

        std::cout
            << "\n----------------------------------------\n";

        std::cout
            << "Entry Offset : 0x"
            << std::hex
            << std::uppercase
            << entryOffset
            << std::dec
            << '\n'

            << "Entry Type : 0x"
            << std::hex
            << std::uppercase
            << static_cast<unsigned>(entry.entryType)
            << std::dec
            << '\n'

            << "Secondary Count : "
            << static_cast<unsigned>(entry.secondaryCount)
            << '\n'

            << "Set Checksum : 0x"
            << std::hex
            << entry.setChecksum
            << '\n'

            << "File Attributes : 0x"
            << entry.fileAttributes
            << std::dec
            << '\n'

            << "Entry Category : "
            << (parsed.isDirectory ? "Directory" : "File")
            << '\n'

            << "Read Only : "
            << (isReadOnly ? "Yes" : "No")
            << '\n'

            << "Hidden : "
            << (isHidden ? "Yes" : "No")
            << '\n'

            << "System : "
            << (isSystem ? "Yes" : "No")
            << '\n'

            << "Archive : "
            << (isArchive ? "Yes" : "No")
            << '\n';
    }

    std::cout
        << "\nTotal File Directory Entries : "
        << parsedEntries.size()
        << '\n';

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}


// ============================================================
// exFAT Stream Extension Entry（0xC0）を解析して表示する
//
// Root Directoryの先頭1クラスタを読み込み、
// Stream Extension Entryを検索する。
//
// 既存のFAT32解析処理には影響しない。
// ============================================================

void ShowExFatStreamExtensionEntries()
{
    std::cout
        << "\n===== exFAT STREAM EXTENSION ENTRIES =====\n";

    // --------------------------------------------------------
    // 1. exFATボリュームを開く
    // --------------------------------------------------------

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 2. Boot Sectorを読み込む
    // --------------------------------------------------------

    exFATBootSector boot{};

    file.seekg(0, std::ios::beg);

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // exFAT識別文字列とBoot Sector署名を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return;
    }

    // --------------------------------------------------------
    // 3. セクタサイズとクラスタサイズを計算する
    // --------------------------------------------------------

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    // 1セクタのバイト数
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // 1クラスタのバイト数
    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // ボリューム全体のバイト数
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // --------------------------------------------------------
    // 4. Root Directoryの開始位置を計算する
    // --------------------------------------------------------

    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // 有効クラスタ番号は2～ClusterCount+1
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // Root Directory開始位置の計算
    //
    // RootOffset =
    //   ClusterHeapOffset
    //   + (RootCluster - 2) * BytesPerCluster
    //
    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // Root Directoryの範囲を確認する
    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // --------------------------------------------------------
    // 5. Root Directoryの先頭1クラスタを読み込む
    // --------------------------------------------------------

    // --------------------------------------------------------
    // STEP 6-4
    // Root Directoryの全クラスタを読み込む
    // --------------------------------------------------------

    // ディレクトリデータ格納用バッファ
    std::vector<uint8_t> directoryBuffer;

    // Root Directoryのクラスタチェーン
    std::vector<uint32_t> clusterChain;

    // STEP 6-2で実装した共通読み込み関数を使用する
    if (!ReadExFatRootDirectoryClusters(
        directoryBuffer,
        clusterChain))
    {
        std::cout
            << "Root Directory read failed.\n";
        return;
    }

    // 読み込み結果を確認する
    if (directoryBuffer.empty() ||
        clusterChain.empty())
    {
        std::cout
            << "Root Directory is empty.\n";
        return;
    }

    // ========================================================
    // STEP 8-7 : Stream Extension Entry共通解析
    // ========================================================

    // 共通パーサーでエントリセットを解析する
    std::vector<ExFatParsedEntry> parsedEntries;

    if (!ParseExFatEntrySets(
        directoryBuffer,
        parsedEntries))
    {
        std::cout
            << "Directory entry parse failed.\n";
        return;
    }

    // 共通パーサーの解析結果を表示する
    for (const auto& parsed : parsedEntries)
    {
        // Stream Extension Entryは0x85の直後
        size_t offset = parsed.bufferOffset + 32;

        // Stream Extension Entryの範囲を確認する
        if (parsed.bufferOffset > directoryBuffer.size() ||
            directoryBuffer.size() - parsed.bufferOffset < 64)
        {
            std::cout
                << "Invalid Stream Extension Entry offset.\n";
            return;
        }

        // 詳細表示に必要な元のエントリを取得する
        ExFatStreamExtensionEntry entry{};

        std::memcpy(
            &entry,
            directoryBuffer.data() + offset,
            sizeof(entry));

        // FirstClusterの有効性を確認する
        bool validCluster =
            parsed.firstCluster >= 2 &&
            static_cast<uint64_t>(parsed.firstCluster) <
            static_cast<uint64_t>(boot.clusterCount) + 2;

        uint64_t dataOffset = 0;

        if (validCluster)
        {
            dataOffset =
                clusterHeapOffset +
                (static_cast<uint64_t>(parsed.firstCluster) - 2)
                * bytesPerCluster;
        }

        // Stream Extension Entryの物理位置を計算する
        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset);

        if (entryOffset == UINT64_MAX)
        {
            std::cout
                << "Invalid Stream Extension Entry offset.\n";
            return;
        }

        std::cout
            << "\n----------------------------------------\n";

        std::cout
            << "Entry Offset : 0x"
            << std::hex
            << std::uppercase
            << entryOffset
            << '\n'

            << "Entry Type : 0x"
            << static_cast<unsigned>(entry.entryType)
            << '\n'

            << "GeneralSecondaryFlags : 0x"
            << static_cast<unsigned>(
                entry.generalSecondaryFlags)
            << std::dec
            << '\n'

            << "NoFatChain : "
            << (parsed.noFatChain ? "Yes" : "No")
            << '\n'

            << "Name Length : "
            << static_cast<unsigned>(entry.nameLength)
            << '\n'

            << "Name Hash : 0x"
            << std::hex
            << entry.nameHash
            << std::dec
            << '\n'

            << "Valid Data Length : "
            << parsed.validDataLength
            << '\n'

            << "First Cluster : "
            << parsed.firstCluster
            << '\n'

            << "Data Length : "
            << parsed.dataLength
            << '\n';

        if (validCluster)
        {
            std::cout
                << "Data Start Offset : 0x"
                << std::hex
                << dataOffset
                << std::dec
                << '\n';
        }
        else if (parsed.firstCluster == 0 &&
            parsed.dataLength == 0)
        {
            std::cout
                << "Data Start Offset : None (empty data)\n";
        }
        else
        {
            std::cout
                << "Data Start Offset : Invalid cluster\n";
        }
    }

    std::cout
        << "\nTotal Stream Extension Entries : "
        << parsedEntries.size()
        << '\n';

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}

// ============================================================
// exFAT File Name Entry（0xC1）を解析する
//
// 1. Boot Sectorを読み込む
// 2. Root Directoryの先頭1クラスタを読み込む
// 3. File Directory Entry（0x85）を検索する
// 4. Stream Extension Entry（0xC0）からNameLengthを取得
// 5. File Name Entry（0xC1）を連結する
// 6. UTF-16をUTF-8に変換して表示する
// ============================================================

void ShowExFatFileNameEntries()
{
    std::cout
        << "\n===== exFAT FILE NAME ENTRIES =====\n";

    // --------------------------------------------------------
    // 1. exFATボリュームを開く
    // --------------------------------------------------------

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 2. Boot Sectorを読み込む
    // --------------------------------------------------------

    exFATBootSector boot{};

    file.seekg(0, std::ios::beg);

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // exFAT識別文字列とBoot Sector署名を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return;
    }

    // --------------------------------------------------------
    // 3. セクタサイズ・クラスタサイズを計算する
    // --------------------------------------------------------

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // ボリューム全体のバイト数
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // --------------------------------------------------------
    // 4. Root Directoryの開始位置を計算する
    // --------------------------------------------------------

    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // クラスタ2がCluster Heapの先頭に対応する
    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // ボリュームの範囲内であることを確認
    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // --------------------------------------------------------
    // 5. Root Directoryの全クラスタを読み込む
    // STEP 6-5
    // --------------------------------------------------------

    // Root Directory全体のデータを格納する
    std::vector<uint8_t> directoryBuffer;

    // Root Directoryを構成するクラスタ番号を格納する
    std::vector<uint32_t> clusterChain;


    // STEP 6-2で実装した共通読み込み関数を使用する
    if (!ReadExFatRootDirectoryClusters(
        directoryBuffer,
        clusterChain))
    {
        std::cout
            << "Root Directory read failed.\n";
        return;
    }
    // 読み込み結果を確認する
    if (directoryBuffer.empty() ||
        clusterChain.empty())
    {
        std::cout
            << "Root Directory is empty.\n";
        return;
    }
    // ========================================================
    // STEP 8-7
    // exFATディレクトリエントリ共通パーサーを使用する
    // ========================================================

    // --------------------------------------------------------
    // 6. 共通パーサーでエントリセットを解析する
    // --------------------------------------------------------

    std::vector<ExFatParsedEntry> parsedEntries;

    if (!ParseExFatEntrySets(
        directoryBuffer,
        parsedEntries))
    {
        std::cout
            << "Directory entry parse failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 7. 解析結果を表示する
    // --------------------------------------------------------

    for (const auto& entry : parsedEntries)
    {
        // エントリセットの開始位置
        size_t offset = entry.bufferOffset;

        // 表示用の元データが存在するか確認する
        if (offset > directoryBuffer.size() ||
            directoryBuffer.size() - offset < 64)
        {
            std::cout
                << "Invalid directory entry offset.\n";
            return;
        }

        // File Directory Entry
        ExFatFileDirectoryEntry fileEntry{};

        std::memcpy(
            &fileEntry,
            directoryBuffer.data() + offset,
            sizeof(fileEntry));

        // Stream Extension Entry
        ExFatStreamExtensionEntry streamEntry{};

        std::memcpy(
            &streamEntry,
            directoryBuffer.data() + offset + 32,
            sizeof(streamEntry));

        // ----------------------------------------------------
        // 8. 物理オフセットを計算する
        // ----------------------------------------------------

        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset);

        if (entryOffset == UINT64_MAX)
        {
            std::cout
                << "Invalid File Directory Entry offset.\n";
            return;
        }

        // ----------------------------------------------------
        // 9. 解析結果を表示する
        // ----------------------------------------------------

        std::cout
            << "\n----------------------------------------\n";

        std::cout
            << "Entry Offset : 0x"
            << std::hex
            << std::uppercase
            << entryOffset
            << std::dec
            << '\n'

            << "Entry Category : "
            << (entry.isDirectory ? "Directory" : "File")
            << '\n'

            << "Secondary Count : "
            << static_cast<unsigned>(
                fileEntry.secondaryCount)
            << '\n'

            << "Name Length : "
            << static_cast<unsigned>(
                streamEntry.nameLength)
            << '\n'

            << "File Name : "
            << entry.name
            << '\n'

            << "First Cluster : "
            << entry.firstCluster
            << '\n'

            << "Data Length : "
            << entry.dataLength
            << '\n'

            << "Valid Data Length : "
            << entry.validDataLength
            << '\n'

            << "No FAT Chain : "
            << (entry.noFatChain ? "Yes" : "No")
            << '\n';
    }

    // --------------------------------------------------------
    // 10. 検索結果を表示する
    // --------------------------------------------------------

    std::cout
        << "\nTotal Files/Directories : "
        << parsedEntries.size()
        << '\n';

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}