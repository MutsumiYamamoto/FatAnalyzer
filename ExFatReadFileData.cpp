#include "ExFatReadFileData.h"
#include "FatReadBootSector.h"  // exFATBootSectorの定義に合わせて変更

#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <iomanip>
#include <algorithm>
#include <limits>

// ============================================================
// exFAT FILE DATA DUMP
//
// 開始クラスタ番号とファイルサイズを指定して、
// ファイル本体を16進数とASCIIで表示する。
//
// STEP 5-6ではNoFatChain=Yesの連続配置ファイルを対象とする。
// FATチェーンを使用するファイルには未対応。
// ============================================================

void ShowExFatDumpFileData()
{
    std::cout
        << "\n===== exFAT FILE DATA DUMP =====\n";

    // --------------------------------------------------------
    // 1. 開始クラスタ番号を入力
    // --------------------------------------------------------

    uint32_t startCluster = 0;

    std::cout << "Input start cluster: ";
    if (!(std::cin >> startCluster))
    {
        std::cout << "Invalid cluster input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    // --------------------------------------------------------
    // 2. ファイルサイズを入力
    // --------------------------------------------------------

    uint64_t fileSize = 0;

    std::cout << "Input file size: ";
    if (!(std::cin >> fileSize))
    {
        std::cout << "Invalid file size input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    // --------------------------------------------------------
    // 3. exFATボリュームを開く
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
    // 4. Boot Sectorを読み込む
    // --------------------------------------------------------

    exFATBootSector boot{};

    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // --------------------------------------------------------
    // 5. セクタサイズ・クラスタサイズを計算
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

    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // --------------------------------------------------------
    // 6. 開始クラスタとファイルサイズの妥当性確認
    // --------------------------------------------------------

    if (startCluster < 2 ||
        static_cast<uint64_t>(startCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid start cluster.\n";
        return;
    }

    if (fileSize == 0)
    {
        std::cout << "File size is zero.\n";
        return;
    }

    // 必要なクラスタ数（切り上げ）
    uint64_t requiredClusters =
        fileSize / bytesPerCluster +
        ((fileSize % bytesPerCluster) != 0 ? 1 : 0);

    // NoFatChain=Yesの場合、クラスタ番号は連続する。
    // 最終クラスタがCluster Heapの範囲内か確認する。
    uint64_t clusterIndex =
        static_cast<uint64_t>(startCluster) - 2;

    if (requiredClusters >
        static_cast<uint64_t>(boot.clusterCount) - clusterIndex)
    {
        std::cout << "File exceeds cluster heap.\n";
        return;
    }

    // --------------------------------------------------------
    // 7. ファイル本体の開始位置を計算
    // --------------------------------------------------------

    // クラスタ2がCluster Heapの先頭に対応する
    uint64_t dataOffset =
        clusterHeapOffset +
        clusterIndex * bytesPerCluster;

    // ファイルデータがボリューム範囲内か確認
    if (dataOffset >= volumeBytes ||
        fileSize > volumeBytes - dataOffset)
    {
        std::cout << "File data outside volume.\n";
        return;
    }

    std::cout
        << "Start Cluster : " << startCluster << '\n'
        << "File Size     : " << fileSize << '\n'
        << "Bytes/Cluster : " << bytesPerCluster << '\n'
        << "Data Offset   : 0x"
        << std::hex << std::uppercase
        << dataOffset
        << std::dec << '\n';

    // --------------------------------------------------------
    // 8. ファイルデータを読み込む
    // --------------------------------------------------------

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(dataOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "File data seek failed.\n";
        return;
    }

    // 大きなファイルでもメモリを大量消費しないよう、
    // 16バイトずつ読み込んで表示する。
    constexpr size_t BYTES_PER_LINE = 16;

    uint64_t remainingBytes = fileSize;
    uint64_t currentOffset = dataOffset;

    std::cout
        << "\n===== DUMP FILE DATA =====\n";

    while (remainingBytes > 0)
    {
        size_t bytesToRead =
            static_cast<size_t>(
                std::min<uint64_t>(
                    remainingBytes,
                    BYTES_PER_LINE
                )
                );

        uint8_t buffer[BYTES_PER_LINE]{};

        file.read(
            reinterpret_cast<char*>(buffer),
            static_cast<std::streamsize>(bytesToRead)
        );

        if (!file)
        {
            std::cout << "\nFile data read failed.\n";
            return;
        }

        // ----------------------------------------------------
        // 9. オフセット表示
        // ----------------------------------------------------

        std::cout
            << std::hex
            << std::uppercase
            << std::setw(8)
            << std::setfill('0')
            << currentOffset
            << " : ";

        // ----------------------------------------------------
        // 10. 16進数表示
        // ----------------------------------------------------

        for (size_t i = 0; i < BYTES_PER_LINE; ++i)
        {
            if (i < bytesToRead)
            {
                std::cout
                    << std::setw(2)
                    << static_cast<unsigned int>(buffer[i])
                    << ' ';
            }
            else
            {
                std::cout << "   ";
            }
        }

        // ----------------------------------------------------
        // 11. ASCII表示
        // ----------------------------------------------------

        std::cout << " |";

        for (size_t i = 0; i < bytesToRead; ++i)
        {
            unsigned char c = buffer[i];

            // ASCIIの表示可能文字はそのまま表示し、
            // 制御文字や非ASCII文字は'.'で表示する。
            if (c >= 0x20 && c <= 0x7E)
            {
                std::cout << static_cast<char>(c);
            }
            else
            {
                std::cout << '.';
            }
        }

        std::cout << "|\n";

        remainingBytes -= bytesToRead;
        currentOffset += bytesToRead;
    }

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');

    std::cout
        << "\nFile data dump completed.\n";
}