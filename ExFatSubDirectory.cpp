#include "ExFatSubDirectory.h"
#include "ExFatDirectoryEntry.h"

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <cstring>
#include <algorithm>
#include <limits>
#include <functional>
#include <unordered_set>

// ============================================================
// UTF-16をUTF-8へ変換する
// サロゲートペアにも対応する
// ============================================================

static void AppendUtf8(
    std::string& output,
    uint32_t codePoint)
{
    if (codePoint <= 0x7F)
    {
        output.push_back(static_cast<char>(codePoint));
    }
    else if (codePoint <= 0x7FF)
    {
        output.push_back(static_cast<char>(0xC0 | (codePoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
    else if (codePoint <= 0xFFFF)
    {
        output.push_back(static_cast<char>(0xE0 | (codePoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
    else
    {
        output.push_back(static_cast<char>(0xF0 | (codePoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3F)));
    }
}

static std::string ConvertUtf16ToUtf8(
    const std::u16string& input)
{
    std::string output;

    for (size_t i = 0; i < input.size(); ++i)
    {
        uint32_t codePoint = input[i];

        if (codePoint >= 0xD800 && codePoint <= 0xDBFF)
        {
            if (i + 1 >= input.size())
                return "";

            uint32_t low = input[++i];

            if (low < 0xDC00 || low > 0xDFFF)
                return "";

            codePoint =
                0x10000 +
                ((codePoint - 0xD800) << 10) +
                (low - 0xDC00);
        }
        else if (codePoint >= 0xDC00 && codePoint <= 0xDFFF)
        {
            return "";
        }

        AppendUtf8(output, codePoint);
    }

    return output;
}

// ============================================================
// STEP 7-2-1
// サブディレクトリエントリ解析
// ============================================================

void ParseExFatDirectoryEntries(
    const ExFatDirectoryData& directory)
{
    constexpr size_t ENTRY_SIZE = 32;

    const auto& buffer = directory.buffer;

    uint32_t entryCount = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= buffer.size();)
    {
        uint8_t entryType = buffer[offset];

        if (entryType == 0x00)
            break;

        if (entryType != EXFAT_ENTRY_FILE)
        {
            offset += ENTRY_SIZE;
            continue;
        }

        ExFatFileDirectoryEntry fileEntry{};

        std::memcpy(
            &fileEntry,
            buffer.data() + offset,
            sizeof(fileEntry));

        size_t secondaryCount =
            fileEntry.secondaryCount;

        size_t remainingEntries =
            (buffer.size() - offset) / ENTRY_SIZE;

        if (secondaryCount < 2 ||
            secondaryCount >= remainingEntries)
        {
            std::cout << "Invalid secondary count.\n";
            break;
        }

        size_t streamOffset =
            offset + ENTRY_SIZE;

        if (buffer[streamOffset] != EXFAT_ENTRY_STREAM)
        {
            std::cout << "Stream Extension Entry missing.\n";
            offset += (secondaryCount + 1) * ENTRY_SIZE;
            continue;
        }

        ExFatStreamExtensionEntry streamEntry{};

        std::memcpy(
            &streamEntry,
            buffer.data() + streamOffset,
            sizeof(streamEntry));

        size_t nameLength = streamEntry.nameLength;

        std::u16string utf16Name;

        for (size_t i = 2; i <= secondaryCount; ++i)
        {
            size_t nameOffset =
                offset + i * ENTRY_SIZE;

            if (buffer[nameOffset] != EXFAT_ENTRY_FILENAME)
                continue;

            ExFatFileNameEntry nameEntry{};

            std::memcpy(
                &nameEntry,
                buffer.data() + nameOffset,
                sizeof(nameEntry));

            for (size_t j = 0; j < 15; ++j)
            {
                if (utf16Name.size() >= nameLength)
                    break;

                utf16Name.push_back(
                    static_cast<char16_t>(
                        nameEntry.fileName[j]));
            }
        }

        bool isDirectory =
            (fileEntry.fileAttributes &
                EXFAT_ATTR_DIRECTORY) != 0;

        bool noFatChain =
            (streamEntry.generalSecondaryFlags &
                EXFAT_NO_FAT_CHAIN) != 0;

        std::string name =
            ConvertUtf16ToUtf8(utf16Name);

        // 連結バッファ内の位置から物理位置を計算
        size_t clusterIndex =
            offset / directory.bytesPerCluster;

        uint64_t offsetInCluster =
            offset % directory.bytesPerCluster;

        if (clusterIndex >= directory.clusterChain.size())
        {
            std::cout << "Invalid directory offset.\n";
            return;
        }

        uint32_t cluster =
            directory.clusterChain[clusterIndex];

        uint64_t physicalOffset =
            directory.clusterHeapOffset +
            (static_cast<uint64_t>(cluster) - 2)
            * directory.bytesPerCluster +
            offsetInCluster;

        std::cout
            << "\n----------------------------------------\n"
            << "Entry Offset : 0x"
            << std::hex << std::uppercase
            << physicalOffset << std::dec << '\n'
            << "Entry Category : "
            << (isDirectory ? "Directory" : "File") << '\n'
            << "File Name : " << name << '\n'
            << "First Cluster : " << streamEntry.firstCluster << '\n'
            << "Data Length : " << streamEntry.dataLength << '\n'
            << "Valid Data Length : " << streamEntry.validDataLength << '\n'
            << "No FAT Chain : "
            << (noFatChain ? "Yes" : "No") << '\n';

        if (utf16Name.size() != nameLength)
        {
            std::cout << "Warning: File name length mismatch.\n";
        }

        ++entryCount;

        offset += (secondaryCount + 1) * ENTRY_SIZE;
    }

    std::cout
        << "\nTotal Files/Directories : "
        << entryCount << '\n';

    std::cout
        << std::dec << std::nouppercase
        << std::setfill(' ');
}

// ============================================================
// STEP 7-2-2
// メニュー20
// ============================================================

void ShowExFatSubDirectoryEntries()
{
    std::cout
        << "\n===== exFAT SUBDIRECTORY ENTRIES =====\n";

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

    ExFatDirectoryData directory;

    if (!ReadExFatDirectoryClusters(
        startCluster,
        dataLength,
        noFatChainInput == 1,
        directory))
    {
        std::cout << "Directory read failed.\n";
        return;
    }

    ParseExFatDirectoryEntries(directory);
}

// ============================================================
// STEP 5 : exFATサブディレクトリ再帰解析
//
// startCluster : 解析開始クラスタ
// dataLength   : ディレクトリのデータ長
// noFatChain   : true = 連続配置
//
// 既存のメニュー20には影響しない
// ============================================================

void ParseExFatDirectoryRecursive(
    uint32_t startCluster,
    uint64_t dataLength,
    bool noFatChain)
{
    constexpr size_t ENTRY_SIZE = 32;
    constexpr int MAX_DEPTH = 32;

    // 循環参照を防止する
    std::unordered_set<uint32_t> visitedClusters;

    std::function<void(uint32_t, uint64_t, bool, int)>
        parseDirectory;

    parseDirectory =
        [&](uint32_t cluster,
            uint64_t length,
            bool noFat,
            int depth)
        {
            // 再帰の深さを制限
            if (depth > MAX_DEPTH)
            {
                std::cout
                    << "Maximum directory depth exceeded.\n";
                return;
            }

            // 不正クラスタ
            if (cluster < 2)
            {
                std::cout
                    << "Invalid directory cluster.\n";
                return;
            }

            // 循環参照の検出
            if (!visitedClusters.insert(cluster).second)
            {
                std::cout
                    << "Directory already visited: "
                    << cluster << '\n';
                return;
            }

            // ディレクトリデータを読み込む
            ExFatDirectoryData directory;

            if (!ReadExFatDirectoryClusters(
                cluster,
                length,
                noFat,
                directory))
            {
                std::cout
                    << "Directory read failed: "
                    << cluster << '\n';
                return;
            }

            const auto& buffer = directory.buffer;

            std::string indent(depth * 2, ' ');

            std::cout
                << indent
                << "[Directory Cluster "
                << cluster << "]\n";

            for (size_t offset = 0;
                offset + ENTRY_SIZE <= buffer.size();)
            {
                uint8_t entryType = buffer[offset];

                // ディレクトリ終端
                if (entryType == 0x00)
                    break;

                if (entryType != EXFAT_ENTRY_FILE)
                {
                    offset += ENTRY_SIZE;
                    continue;
                }

                ExFatFileDirectoryEntry fileEntry{};

                std::memcpy(
                    &fileEntry,
                    buffer.data() + offset,
                    sizeof(fileEntry));

                size_t secondaryCount =
                    fileEntry.secondaryCount;

                size_t remainingEntries =
                    (buffer.size() - offset) / ENTRY_SIZE;

                if (secondaryCount < 2 ||
                    secondaryCount >= remainingEntries)
                {
                    std::cout
                        << indent
                        << "Invalid secondary count.\n";
                    break;
                }

                size_t streamOffset =
                    offset + ENTRY_SIZE;

                if (buffer[streamOffset] != EXFAT_ENTRY_STREAM)
                {
                    offset +=
                        (secondaryCount + 1) * ENTRY_SIZE;
                    continue;
                }

                ExFatStreamExtensionEntry streamEntry{};

                std::memcpy(
                    &streamEntry,
                    buffer.data() + streamOffset,
                    sizeof(streamEntry));

                std::u16string utf16Name;

                for (size_t i = 2;
                    i <= secondaryCount; ++i)
                {
                    size_t nameOffset =
                        offset + i * ENTRY_SIZE;

                    if (buffer[nameOffset] !=
                        EXFAT_ENTRY_FILENAME)
                    {
                        continue;
                    }

                    ExFatFileNameEntry nameEntry{};

                    std::memcpy(
                        &nameEntry,
                        buffer.data() + nameOffset,
                        sizeof(nameEntry));

                    for (size_t j = 0; j < 15; ++j)
                    {
                        if (utf16Name.size() >=
                            streamEntry.nameLength)
                        {
                            break;
                        }

                        utf16Name.push_back(
                            static_cast<char16_t>(
                                nameEntry.fileName[j]));
                    }
                }

                std::string name =
                    ConvertUtf16ToUtf8(utf16Name);

                bool isDirectory =
                    (fileEntry.fileAttributes &
                        EXFAT_ATTR_DIRECTORY) != 0;

                bool childNoFatChain =
                    (streamEntry.generalSecondaryFlags &
                        EXFAT_NO_FAT_CHAIN) != 0;

                uint32_t childCluster =
                    streamEntry.firstCluster;

                uint64_t childLength =
                    streamEntry.dataLength;

                // ファイル・ディレクトリ情報を表示
                std::cout
                    << indent
                    << (isDirectory ? "[DIR] " : "[FILE] ")
                    << name
                    << "  Cluster="
                    << childCluster
                    << "  Size="
                    << childLength
                    << '\n';

                // 次のエントリ位置を確定してから再帰する
                offset +=
                    (secondaryCount + 1) * ENTRY_SIZE;

                // サブディレクトリなら再帰解析
                if (isDirectory)
                {
                    parseDirectory(
                        childCluster,
                        childLength,
                        childNoFatChain,
                        depth + 1);
                }
            }
        };

    // 最初のディレクトリから解析開始
    parseDirectory(
        startCluster,
        dataLength,
        noFatChain,
        0);
}
