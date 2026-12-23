#include "ExFatSubDirectory.h"
#include "ExFatDirectoryEntry.h"
#include "ExFatString.h"
#include "ExFatEntryParser.h"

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
// STEP 8-7
// サブディレクトリエントリ共通解析
//
// 0x85 / 0xC0 / 0xC1 の解析を共通パーサーに委譲する。
// ディレクトリの読み込み処理は変更しない。
// ============================================================

void ParseExFatDirectoryEntries(
    const ExFatDirectoryData& directory)
{
    // --------------------------------------------------------
    // 1. 共通パーサーでエントリセットを解析する
    // --------------------------------------------------------

    std::vector<ExFatParsedEntry> parsedEntries;

    if (!ParseExFatEntrySets(
        directory.buffer,
        parsedEntries))
    {
        std::cout
            << "Subdirectory entry parse failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 2. 解析結果を表示する
    // --------------------------------------------------------

    for (const auto& entry : parsedEntries)
    {
        // エントリセットの連結バッファ内位置
        size_t offset = entry.bufferOffset;

        // クラスタサイズの異常を確認する
        if (directory.bytesPerCluster == 0)
        {
            std::cout
                << "Invalid bytes per cluster.\n";
            return;
        }

        // バッファ内のクラスタ番号位置を計算する
        size_t clusterIndex =
            static_cast<size_t>(
                offset / directory.bytesPerCluster);

        // クラスタ内の相対位置を計算する
        uint64_t offsetInCluster =
            offset % directory.bytesPerCluster;

        // クラスタチェーンの範囲を確認する
        if (clusterIndex >= directory.clusterChain.size())
        {
            std::cout
                << "Invalid directory offset.\n";
            return;
        }

        // 実際のクラスタ番号を取得する
        uint32_t cluster =
            directory.clusterChain[clusterIndex];

        // ----------------------------------------------------
        // 3. 物理オフセットを計算する
        // ----------------------------------------------------

        uint64_t physicalOffset =
            directory.clusterHeapOffset +
            (static_cast<uint64_t>(cluster) - 2)
            * directory.bytesPerCluster +
            offsetInCluster;

        // ----------------------------------------------------
        // 4. 解析結果を表示する
        // ----------------------------------------------------

        std::cout
            << "\n----------------------------------------\n"

            << "Entry Offset : 0x"
            << std::hex
            << std::uppercase
            << physicalOffset
            << std::dec
            << '\n'

            << "Entry Category : "
            << (entry.isDirectory ? "Directory" : "File")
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
    // 5. エントリ数を表示する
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
// STEP 8-7
// exFATディレクトリツリー再帰解析（共通パーサー使用）
//
// 既存の再帰処理、循環参照防止、最大深度制限を維持する。
// エントリセット解析のみ共通パーサーへ委譲する。
// ============================================================

void ParseExFatDirectoryRecursive(
    uint32_t startCluster,
    uint64_t dataLength,
    bool noFatChain)
{
    constexpr int MAX_DEPTH = 32;

    // 同じディレクトリを繰り返し解析しないための集合
    std::unordered_set<uint32_t> visitedClusters;

    // 再帰処理用関数
    std::function<void(uint32_t, uint64_t, bool, int)>
        parseDirectory;

    parseDirectory =
        [&](uint32_t cluster,
            uint64_t length,
            bool noFat,
            int depth)
        {
            // ------------------------------------------------
            // 1. 再帰深度を確認する
            // ------------------------------------------------

            if (depth > MAX_DEPTH)
            {
                std::cout
                    << "Maximum directory depth exceeded.\n";
                return;
            }

            // ------------------------------------------------
            // 2. クラスタ番号を確認する
            // ------------------------------------------------

            if (cluster < 2)
            {
                std::cout
                    << "Invalid directory cluster.\n";
                return;
            }

            // ------------------------------------------------
            // 3. 循環参照を検出する
            // ------------------------------------------------

            if (!visitedClusters.insert(cluster).second)
            {
                std::cout
                    << "Directory already visited: "
                    << cluster
                    << '\n';
                return;
            }

            // ------------------------------------------------
            // 4. ディレクトリデータを読み込む
            // ------------------------------------------------

            ExFatDirectoryData directory;

            if (!ReadExFatDirectoryClusters(
                cluster,
                length,
                noFat,
                directory))
            {
                std::cout
                    << "Directory read failed: "
                    << cluster
                    << '\n';
                return;
            }

            // ------------------------------------------------
            // 5. 共通パーサーでエントリセットを解析する
            // ------------------------------------------------

            std::vector<ExFatParsedEntry> parsedEntries;

            if (!ParseExFatEntrySets(
                directory.buffer,
                parsedEntries))
            {
                std::cout
                    << "Directory entry parse failed: "
                    << cluster
                    << '\n';
                return;
            }

            // ------------------------------------------------
            // 6. ディレクトリ情報を表示する
            // ------------------------------------------------

            std::string indent(depth * 2, ' ');

            std::cout
                << indent
                << "[Directory Cluster "
                << cluster
                << "]\n";

            // ------------------------------------------------
            // 7. 解析済みエントリを順番に処理する
            // ------------------------------------------------

            for (const auto& entry : parsedEntries)
            {
                // ファイル・ディレクトリ情報を表示
                std::cout
                    << indent
                    << (entry.isDirectory ? "[DIR] " : "[FILE] ")
                    << entry.name
                    << " Cluster="
                    << entry.firstCluster
                    << " Size="
                    << entry.dataLength
                    << '\n';

                // ------------------------------------------------
                // 8. サブディレクトリなら再帰解析する
                // ------------------------------------------------

                if (entry.isDirectory)
                {
                    parseDirectory(
                        entry.firstCluster,
                        entry.dataLength,
                        entry.noFatChain,
                        depth + 1);
                }
            }
        };

    // --------------------------------------------------------
    // 9. 指定された開始ディレクトリから解析を開始する
    // --------------------------------------------------------

    parseDirectory(
        startCluster,
        dataLength,
        noFatChain,
        0);
}