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
#include <windows.h>

#include "FatReadBootSector.h"
#include "ExFatDirectoryEntry.h"
#include "ExFatDirectory.h"
#include "ExFatReadRootDirectory.h"


// ============================================================
// UTF-16文字列をUTF-8文字列に変換する
//
// Windows APIのWideCharToMultiByte()を使用する。
// 日本語を含むファイル名の表示に対応する。
// ============================================================

static std::string ExFatUtf16ToUtf8(
    const std::u16string& utf16)
{
    if (utf16.empty())
    {
        return "";
    }

    // Windowsではwchar_tが16ビットであることを確認
    static_assert(sizeof(wchar_t) == 2);

    // UTF-16文字列をWindows APIに渡す
    const wchar_t* wideString =
        reinterpret_cast<const wchar_t*>(utf16.data());

    int wideLength =
        static_cast<int>(utf16.size());

    // UTF-8変換後に必要なバイト数を取得
    int utf8Length = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        wideString,
        wideLength,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (utf8Length <= 0)
    {
        return "";
    }

    // UTF-8文字列用バッファを確保
    std::string utf8(
        static_cast<size_t>(utf8Length),
        '\0'
    );

    // UTF-16からUTF-8へ変換
    int result = WideCharToMultiByte(
        CP_UTF8,
        WC_ERR_INVALID_CHARS,
        wideString,
        wideLength,
        utf8.data(),
        utf8Length,
        nullptr,
        nullptr
    );

    if (result != utf8Length)
    {
        return "";
    }

    return utf8;
}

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

    // --------------------------------------------------------
    // 6. 32バイト単位でFile Directory Entryを検索する
    // --------------------------------------------------------

    constexpr size_t ENTRY_SIZE =
        sizeof(ExFatFileDirectoryEntry);

    uint32_t entryCount = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();
        offset += ENTRY_SIZE)
    {
        // エントリの先頭1バイトを取得
        uint8_t entryType = directoryBuffer[offset];

        // 0x00はディレクトリエントリの終端
        if (entryType == 0x00)
        {
            break;
        }

        // File Directory Entry（0x85）以外はスキップ
        if (entryType != EXFAT_ENTRY_FILE)
        {
            continue;
        }

        // ----------------------------------------------------
        // 7. File Directory Entryを構造体へコピーする
        // ----------------------------------------------------

        ExFatFileDirectoryEntry entry{};

        std::memcpy(
            &entry,
            directoryBuffer.data() + offset,
            sizeof(entry)
        );

        ++entryCount;

        // ----------------------------------------------------
        // 8. ファイル属性を判定する
        // ----------------------------------------------------

        bool isDirectory =
            (entry.fileAttributes & EXFAT_ATTR_DIRECTORY) != 0;

        bool isReadOnly =
            (entry.fileAttributes & EXFAT_ATTR_READ_ONLY) != 0;

        bool isHidden =
            (entry.fileAttributes & EXFAT_ATTR_HIDDEN) != 0;

        bool isSystem =
            (entry.fileAttributes & EXFAT_ATTR_SYSTEM) != 0;

        bool isArchive =
            (entry.fileAttributes & EXFAT_ATTR_ARCHIVE) != 0;

        // ----------------------------------------------------
        // 9. 解析結果を表示する
        // ----------------------------------------------------
        // ----------------------------------------------------
        // Root Directory内の相対位置から
        // 実際のボリューム内バイト位置を計算する
        // ----------------------------------------------------

        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset
            );

        // オフセット計算に失敗した場合
        if (entryOffset == UINT64_MAX)
        {
            std::cout
                << "Invalid File Name Entry offset.\n";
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

            << "Secondary Count    : "
            << std::dec
            << static_cast<unsigned>(entry.secondaryCount)
            << '\n'

            << "Set Checksum       : 0x"
            << std::hex
            << entry.setChecksum
            << '\n'

            << "File Attributes    : 0x"
            << entry.fileAttributes
            << std::dec
            << '\n'

            << "Entry Category     : "
            << (isDirectory ? "Directory" : "File")
            << '\n'

            << "Read Only          : "
            << (isReadOnly ? "Yes" : "No")
            << '\n'

            << "Hidden             : "
            << (isHidden ? "Yes" : "No")
            << '\n'

            << "System             : "
            << (isSystem ? "Yes" : "No")
            << '\n'

            << "Archive            : "
            << (isArchive ? "Yes" : "No")
            << '\n';
    }

    // --------------------------------------------------------
    // 10. 検索結果を表示する
    // --------------------------------------------------------

    std::cout
        << "\nTotal File Directory Entries : "
        << entryCount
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

    // --------------------------------------------------------
    // 6. Stream Extension Entryを検索する
    // --------------------------------------------------------

    constexpr size_t ENTRY_SIZE =
        sizeof(ExFatStreamExtensionEntry);

    uint32_t entryCount = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();
        offset += ENTRY_SIZE)
    {
        // エントリの先頭1バイトを取得する
        uint8_t entryType = directoryBuffer[offset];

        // 0x00はディレクトリエントリの終端
        if (entryType == 0x00)
        {
            break;
        }

        // Stream Extension Entry（0xC0）以外はスキップ
        if (entryType != EXFAT_ENTRY_STREAM)
        {
            continue;
        }

        // ----------------------------------------------------
        // 7. Stream Extension Entryを構造体へコピーする
        // ----------------------------------------------------

        ExFatStreamExtensionEntry entry{};

        std::memcpy(
            &entry,
            directoryBuffer.data() + offset,
            sizeof(entry)
        );

        ++entryCount;

        // ----------------------------------------------------
        // 8. GeneralSecondaryFlagsを解析する
        // ----------------------------------------------------

        // NoFatChainはbit 1（0x02）
        //
        // 1 : FATチェーンを使用しない連続配置
        // 0 : FATチェーンを使用する
        //
        bool noFatChain =
            (entry.generalSecondaryFlags &
                EXFAT_NO_FAT_CHAIN) != 0;

        // ----------------------------------------------------
        // 9. ファイルデータの開始位置を計算する
        // ----------------------------------------------------

        // FirstClusterが0の場合は、データを持たない
        // 空ファイルなどの可能性がある。
        //
        // 有効なクラスタ番号の場合のみ開始位置を計算する。
        //
        bool validCluster =
            entry.firstCluster >= 2 &&
            static_cast<uint64_t>(entry.firstCluster) <
            static_cast<uint64_t>(boot.clusterCount) + 2;

        uint64_t dataOffset = 0;

        if (validCluster)
        {
            // Cluster Heapの先頭はクラスタ2
            dataOffset =
                clusterHeapOffset +
                (static_cast<uint64_t>(entry.firstCluster) - 2)
                * bytesPerCluster;
        }

        // ----------------------------------------------------
        // 10. 解析結果を表示する
        // ----------------------------------------------------
        // Stream Extension Entryの物理オフセットを計算する
        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset
            );

        // オフセット計算に失敗した場合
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

            << "Entry Type            : 0x"
            << static_cast<unsigned>(entry.entryType)
            << '\n'

            << "GeneralSecondaryFlags : 0x"
            << static_cast<unsigned>(
                entry.generalSecondaryFlags)
            << std::dec
            << '\n'

            << "NoFatChain            : "
            << (noFatChain ? "Yes" : "No")
            << '\n'

            << "Name Length           : "
            << static_cast<unsigned>(entry.nameLength)
            << '\n'

            << "Name Hash             : 0x"
            << std::hex
            << entry.nameHash
            << std::dec
            << '\n'

            << "Valid Data Length     : "
            << entry.validDataLength
            << '\n'

            << "First Cluster         : "
            << entry.firstCluster
            << '\n'

            << "Data Length           : "
            << entry.dataLength
            << '\n';

        if (validCluster)
        {
            std::cout
                << "Data Start Offset     : 0x"
                << std::hex
                << dataOffset
                << std::dec
                << '\n';
        }
        else if (entry.firstCluster == 0 &&
            entry.dataLength == 0)
        {
            std::cout
                << "Data Start Offset     : None (empty data)\n";
        }
        else
        {
            std::cout
                << "Data Start Offset     : Invalid cluster\n";
        }
    }

    // --------------------------------------------------------
    // 11. 検索結果を表示する
    // --------------------------------------------------------

    std::cout
        << "\nTotal Stream Extension Entries : "
        << entryCount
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
    // --------------------------------------------------------
    // 6. File Directory Entry（0x85）を検索する
    // --------------------------------------------------------

    constexpr size_t ENTRY_SIZE = 32;

    uint32_t fileCount = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();)
    {
        uint8_t entryType = directoryBuffer[offset];

        // 0x00はディレクトリエントリの終端
        if (entryType == 0x00)
        {
            break;
        }

        // File Directory Entry以外は次へ進む
        if (entryType != EXFAT_ENTRY_FILE)
        {
            offset += ENTRY_SIZE;
            continue;
        }

        // File Directory Entryを取得
        ExFatFileDirectoryEntry fileEntry{};

        std::memcpy(
            &fileEntry,
            directoryBuffer.data() + offset,
            sizeof(fileEntry)
        );

        // SecondaryCountは後続エントリ数
        size_t secondaryCount =
            fileEntry.secondaryCount;

        // エントリセット全体がバッファ内にあるか確認
        size_t remainingEntries =
            (directoryBuffer.size() - offset) / ENTRY_SIZE;

        if (secondaryCount == 0 ||
            secondaryCount >= remainingEntries)
        {
            // エラーが発生したエントリの物理位置を計算
            uint64_t errorOffset =
                GetExFatDirectoryEntryOffset(
                    offset,
                    clusterChain,
                    bytesPerCluster,
                    clusterHeapOffset
                );

            std::cout
                << "Invalid secondary count at offset ";

            if (errorOffset == UINT64_MAX)
            {
                std::cout << "(unknown)\n";
            }
            else
            {
                std::cout
                    << "0x"
                    << std::hex
                    << std::uppercase
                    << errorOffset
                    << std::dec
                    << '\n';
            }

            break;
        }

        // ----------------------------------------------------
        // 7. Stream Extension Entry（0xC0）を取得
        // ----------------------------------------------------

        size_t streamOffset =
            offset + ENTRY_SIZE;

        if (directoryBuffer[streamOffset] != EXFAT_ENTRY_STREAM)
        {
            std::cout
                << "Stream Extension Entry not found.\n";

            offset +=
                (secondaryCount + 1) * ENTRY_SIZE;

            continue;
        }

        ExFatStreamExtensionEntry streamEntry{};

        std::memcpy(
            &streamEntry,
            directoryBuffer.data() + streamOffset,
            sizeof(streamEntry)
        );

        // ファイル名のUTF-16コード単位数
        size_t nameLength =
            streamEntry.nameLength;

        // ----------------------------------------------------
        // 8. File Name Entry（0xC1）を連結する
        // ----------------------------------------------------

        std::u16string utf16Name;

        // Stream Extension Entryの後続を調べる
        for (size_t i = 2; i <= secondaryCount; ++i)
        {
            size_t nameEntryOffset =
                offset + i * ENTRY_SIZE;

            // File Name Entry以外はスキップする
            if (directoryBuffer[nameEntryOffset] !=
                EXFAT_ENTRY_FILENAME)
            {
                continue;
            }

            ExFatFileNameEntry nameEntry{};

            std::memcpy(
                &nameEntry,
                directoryBuffer.data() + nameEntryOffset,
                sizeof(nameEntry)
            );

            // 1エントリに最大15個のUTF-16コード単位
            for (size_t j = 0; j < 15; ++j)
            {
                // NameLength分だけ取得する
                if (utf16Name.size() >= nameLength)
                {
                    break;
                }

                utf16Name.push_back(
                    static_cast<char16_t>(
                        nameEntry.fileName[j])
                );
            }
        }

        // ----------------------------------------------------
        // 9. UTF-16からUTF-8へ変換する
        // ----------------------------------------------------

        std::string utf8Name =
            ExFatUtf16ToUtf8(utf16Name);

        // ----------------------------------------------------
        // 10. 解析結果を表示する
        // ----------------------------------------------------

        bool isDirectory =
            (fileEntry.fileAttributes &
                EXFAT_ATTR_DIRECTORY) != 0;

        // GeneralSecondaryFlagsのビット1を確認する
        // 1の場合、データは連続クラスタに配置され、
        // FATチェーンを使用しない
        bool noFatChain =
            (streamEntry.generalSecondaryFlags & 0x02) != 0;

        // --------------------------------------------------------
        // Root Directory内の相対位置から
        // 実際のボリューム内バイト位置を計算する
        // --------------------------------------------------------

        uint64_t entryOffset =
            GetExFatDirectoryEntryOffset(
                offset,
                clusterChain,
                bytesPerCluster,
                clusterHeapOffset
            );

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

            << "Entry Category : "
            << (isDirectory ? "Directory" : "File")
            << '\n'

            << "Secondary Count : "
            << secondaryCount
            << '\n'

            << "Name Length : "
            << nameLength
            << '\n'

            << "File Name : "
            << utf8Name
            << '\n'

            // ファイルまたはディレクトリの開始クラスタ
            << "First Cluster : "
            << streamEntry.firstCluster
            << '\n'

            // データ領域の長さ（バイト単位）
            << "Data Length : "
            << streamEntry.dataLength
            << '\n'

            // 有効なデータの長さ（バイト単位）
            << "Valid Data Length : "
            << streamEntry.validDataLength
            << '\n'

            // FATチェーンを使用しない場合はYes
            << "No FAT Chain : "
            << (noFatChain ? "Yes" : "No")
            << '\n';

        if (utf16Name.size() != nameLength)
        {
            std::cout
                << "Warning: File name length mismatch.\n";
        }

        ++fileCount;

        // ----------------------------------------------------
        // 11. 次のエントリセットへ進む
        // ----------------------------------------------------

        offset +=
            (secondaryCount + 1) * ENTRY_SIZE;
    }

    // --------------------------------------------------------
    // 12. 検索結果を表示する
    // --------------------------------------------------------

    std::cout
        << "\nTotal Files/Directories : "
        << fileCount
        << '\n';

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}