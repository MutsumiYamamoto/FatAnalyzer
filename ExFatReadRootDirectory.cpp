#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <cstring>
#include <limits>
#include <array>
#include <algorithm>
#include <vector>
#include <unordered_set>


#include "FatReadBootSector.h"
#include "ExFatReadRootDirectory.h"

// exFAT Root Directoryの開始アドレスを表示する
void ShowExFatRootDirectoryOffset()
{
    std::cout
        << "\n===== exFAT ROOT DIRECTORY OFFSET =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // Boot Sector格納用構造体
    exFATBootSector boot{};

    // ボリューム先頭へ移動する
    file.seekg(0, std::ios::beg);

    if (!file)
    {
        std::cout << "Seek failed.\n";
        return;
    }

    // exFAT Boot Sectorを読み込む
    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // exFATの識別文字列を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0)
    {
        std::cout << "Not an exFAT volume.\n";
        return;
    }

    // Boot Sector署名を確認する
    if (boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid Boot Sector signature.\n";
        return;
    }

    // セクタサイズとクラスタサイズの妥当性を確認する
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift)
    {
        std::cout << "Invalid sector or cluster size.\n";
        return;
    }

    // セクタサイズを計算する
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // 1クラスタ当たりのセクタ数を計算する
    uint64_t sectorsPerCluster =
        1ULL << boot.sectorsPerClusterShift;

    // 1クラスタのバイト数を計算する
    uint64_t bytesPerCluster =
        bytesPerSector * sectorsPerCluster;

    // Root Directoryの開始クラスタ番号
    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // クラスタ番号の妥当性を確認する
    // exFATの有効クラスタ番号は2～ClusterCount+1
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // Cluster Heapの開始バイト位置を計算する
    uint64_t clusterHeapByteOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // Root Directoryの開始バイト位置を計算する
    // クラスタ2がCluster Heapの先頭に対応する
    uint64_t rootDirectoryByteOffset =
        clusterHeapByteOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // Root Directoryがボリューム範囲内にあるか確認する
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    if (rootDirectoryByteOffset >= volumeBytes ||
        bytesPerCluster >
        volumeBytes - rootDirectoryByteOffset)
    {
        std::cout << "Root Directory offset outside volume.\n";
        return;
    }

    // 計算結果を表示する
    std::cout << std::dec;

    std::cout
        << "Bytes Per Sector       : "
        << bytesPerSector << '\n'

        << "Sectors Per Cluster    : "
        << sectorsPerCluster << '\n'

        << "Bytes Per Cluster      : "
        << bytesPerCluster << '\n'

        << "Cluster Heap Offset    : "
        << boot.clusterHeapOffset << '\n'

        << "Root Directory Cluster : "
        << rootCluster << '\n'

        << "Cluster Heap Byte Pos  : "
        << clusterHeapByteOffset << '\n'

        << "Root Directory Byte Pos: "
        << rootDirectoryByteOffset << '\n';

    // 16進数でも開始アドレスを表示する
    std::cout
        << "Root Directory HEX Pos : 0x"
        << std::hex
        << std::uppercase
        << rootDirectoryByteOffset
        << std::dec
        << std::nouppercase
        << '\n';
}

// exFAT Root DirectoryのRAWデータを表示する
void ShowExFatRootDirectoryRaw()
{
    std::cout
        << "\n===== exFAT ROOT DIRECTORY RAW =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // Boot Sectorを格納する構造体
    exFATBootSector boot{};

    // ボリューム先頭に移動する
    file.seekg(0, std::ios::beg);

    if (!file)
    {
        std::cout << "Boot Sector seek failed.\n";
        return;
    }

    // Boot Sectorを読み込む
    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout << "Boot Sector read failed.\n";
        return;
    }

    // exFAT識別文字列を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0)
    {
        std::cout << "Not an exFAT volume.\n";
        return;
    }

    // Boot Sector署名を確認する
    if (boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid Boot Sector signature.\n";
        return;
    }

    // セクタサイズ・クラスタサイズを確認する
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift)
    {
        std::cout << "Invalid sector or cluster size.\n";
        return;
    }

    // 1セクタのバイト数
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // 1クラスタのバイト数
    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Root Directoryの開始クラスタ番号
    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // クラスタ番号の妥当性を確認する
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapByteOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // Root Directoryの開始バイト位置
    //
    // exFATではクラスタ2がCluster Heapの先頭に対応する
    //
    // RootOffset =
    //   ClusterHeapOffset * BytesPerSector
    //   + (RootCluster - 2) * BytesPerCluster
    //
    uint64_t rootDirectoryByteOffset =
        clusterHeapByteOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // 読み込み範囲がボリューム内に収まるか確認する
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    if (rootDirectoryByteOffset >= volumeBytes ||
        bytesPerSector >
        volumeBytes - rootDirectoryByteOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // 今回はRoot Directory先頭の1セクタだけを読み込む
    // セクタサイズはBoot Sectorから取得する
    std::array<uint8_t, 4096> buffer{};

    size_t bytesToRead =
        static_cast<size_t>(bytesPerSector);

    // RAWデータの読み込み位置へ移動する
    file.clear();

    file.seekg(
        static_cast<std::streamoff>(rootDirectoryByteOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Root Directory seek failed.\n";
        return;
    }

    // 1セクタ分のRAWデータを読み込む
    file.read(
        reinterpret_cast<char*>(buffer.data()),
        static_cast<std::streamsize>(bytesToRead)
    );

    if (!file)
    {
        std::cout << "Root Directory read failed.\n";
        return;
    }

    // 読み込み情報を表示する
    std::cout
        << "Root Cluster : "
        << std::dec << rootCluster << '\n'

        << "Start Offset : 0x"
        << std::hex
        << std::uppercase
        << rootDirectoryByteOffset
        << std::dec
        << std::nouppercase
        << '\n'

        << "Read Bytes   : "
        << bytesToRead
        << "\n\n";

    // HEX + ASCII DUMP
    // 1行16バイトで表示する
    for (size_t i = 0; i < bytesToRead; i += 16)
    {
        size_t lineSize =
            std::min<size_t>(16, bytesToRead - i);

        // 行の先頭アドレスを表示する
        std::cout
            << std::hex
            << std::uppercase
            << std::setw(8)
            << std::setfill('0')
            << rootDirectoryByteOffset + i
            << " : ";

        // HEX表示
        for (size_t j = 0; j < 16; ++j)
        {
            if (j < lineSize)
            {
                std::cout
                    << std::setw(2)
                    << static_cast<unsigned>(buffer[i + j])
                    << ' ';
            }
            else
            {
                std::cout << "   ";
            }
        }

        // ASCII表示
        std::cout << ": ";

        for (size_t j = 0; j < lineSize; ++j)
        {
            uint8_t c = buffer[i + j];

            // 表示可能なASCII文字だけを表示する
            // それ以外は '.' に置き換える
            if (c >= 0x20 && c <= 0x7E)
            {
                std::cout << static_cast<char>(c);
            }
            else
            {
                std::cout << '.';
            }
        }

        std::cout << '\n';
    }

    // 表示設定を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');

    std::cout << "Dump completed.\n";
}


// exFAT Allocation Bitmap Entryを検索して表示する
void ShowExFatAllocationBitmapEntry()
{
    std::cout
        << "\n===== exFAT ALLOCATION BITMAP ENTRY =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // Boot Sectorを読み込む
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

    // exFAT識別文字列を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return;
    }

    // セクタサイズ・クラスタサイズを検証する
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    // セクタサイズを計算する
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // クラスタサイズを計算する
    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Root Directoryの開始クラスタ
    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // 有効クラスタ番号の範囲を確認する
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // Root Directoryの開始バイト位置
    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    // ボリューム範囲を確認する
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // 1クラスタ分の読み込みバッファを確保する
    std::vector<uint8_t> buffer(
        static_cast<size_t>(bytesPerCluster)
    );

    // Root Directoryの開始位置へ移動
    file.clear();

    file.seekg(
        static_cast<std::streamoff>(rootDirectoryOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Root Directory seek failed.\n";
        return;
    }

    // 1クラスタ全体を読み込む
    file.read(
        reinterpret_cast<char*>(buffer.data()),
        static_cast<std::streamsize>(buffer.size())
    );

    if (!file)
    {
        std::cout << "Root Directory read failed.\n";
        return;
    }

    // 32バイト単位でディレクトリエントリを検索する
    constexpr size_t ENTRY_SIZE = 32;

    bool found = false;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= buffer.size();
        offset += ENTRY_SIZE)
    {
        // エントリの先頭1バイトがEntryType
        uint8_t entryType = buffer[offset];

        // 0x00はディレクトリエントリの終端
        if (entryType == 0x00)
        {
            break;
        }

        // Allocation Bitmap Entryは0x81
        if (entryType != 0x81)
        {
            continue;
        }

        // Bitmap Entryを発見
        found = true;

        // BitmapFlagsはエントリ先頭から1バイト目
        uint8_t bitmapFlags =
            buffer[offset + 1];

        // FirstClusterはエントリ先頭から20バイト目
        // リトルエンディアンの32ビット値
        uint32_t firstCluster = 0;

        for (int i = 0; i < 4; ++i)
        {
            firstCluster |=
                static_cast<uint32_t>(
                    buffer[offset + 20 + i]
                    ) << (i * 8);
        }

        // DataLengthはエントリ先頭から24バイト目
        // リトルエンディアンの64ビット値
        uint64_t dataLength = 0;

        for (int i = 0; i < 8; ++i)
        {
            dataLength |=
                static_cast<uint64_t>(
                    buffer[offset + 24 + i]
                    ) << (i * 8);
        }

        // Bitmap開始クラスタの妥当性を確認
        if (firstCluster < 2 ||
            static_cast<uint64_t>(firstCluster) >=
            static_cast<uint64_t>(boot.clusterCount) + 2)
        {
            std::cout << "Invalid Bitmap cluster.\n";
            return;
        }

        // Bitmapデータ長の妥当性を確認する
        // 1クラスタにつき1ビット必要
        uint64_t requiredBytes =
            (static_cast<uint64_t>(boot.clusterCount) + 7) / 8;

        if (dataLength < requiredBytes)
        {
            std::cout << "Bitmap data length is too small.\n";
            return;
        }

        // Bitmap開始バイト位置を計算する
        uint64_t bitmapByteOffset =
            clusterHeapOffset +
            (static_cast<uint64_t>(firstCluster) - 2)
            * bytesPerCluster;

        // Bitmapの開始位置がボリューム内か確認する
        if (bitmapByteOffset >= volumeBytes)
        {
            std::cout << "Bitmap offset outside volume.\n";
            return;
        }

        // 取得結果を表示する
        std::cout << std::dec;

        std::cout
            << "Entry Offset          : 0x"
            << std::hex
            << std::uppercase
            << rootDirectoryOffset + offset
            << std::dec
            << '\n'

            << "Entry Type            : 0x"
            << std::hex
            << std::uppercase
            << static_cast<unsigned>(entryType)
            << std::dec
            << '\n'

            << "Bitmap Flags          : 0x"
            << std::hex
            << static_cast<unsigned>(bitmapFlags)
            << std::dec
            << '\n'

            << "Bitmap First Cluster  : "
            << firstCluster
            << '\n'

            << "Bitmap Data Length    : "
            << dataLength
            << " bytes\n"

            << "Bitmap Start Offset   : 0x"
            << std::hex
            << bitmapByteOffset
            << std::dec
            << std::nouppercase
            << '\n';

        break;
    }

    if (!found)
    {
        std::cout
            << "Allocation Bitmap Entry not found "
            << "in the first root directory cluster.\n";
    }
}

// exFAT Allocation Bitmap本体を読み込み、HEX DUMPする
void ShowExFatAllocationBitmapRaw()
{
    std::cout
        << "\n===== exFAT ALLOCATION BITMAP RAW =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // ==================================================
    // 1. Boot Sectorの読み込み
    // ==================================================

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

    // セクタ・クラスタサイズの妥当性を確認する
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    // セクタサイズ
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // クラスタサイズ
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

    // ==================================================
    // 2. Root Directoryの開始位置を計算
    // ==================================================

    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    // クラスタ番号の範囲を確認する
    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // ==================================================
    // 3. Root Directoryを読み込む
    // ==================================================

    // 今回は先頭1クラスタを検索対象とする
    std::vector<uint8_t> directoryBuffer(
        static_cast<size_t>(bytesPerCluster)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(rootDirectoryOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Root Directory seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(directoryBuffer.data()),
        static_cast<std::streamsize>(directoryBuffer.size())
    );

    if (!file)
    {
        std::cout << "Root Directory read failed.\n";
        return;
    }

    // ==================================================
    // 4. Allocation Bitmap Entryを検索
    // ==================================================

    constexpr size_t ENTRY_SIZE = 32;

    bool found = false;

    uint32_t bitmapFirstCluster = 0;
    uint64_t bitmapDataLength = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();
        offset += ENTRY_SIZE)
    {
        uint8_t entryType = directoryBuffer[offset];

        // 0x00はディレクトリエントリの終端
        if (entryType == 0x00)
        {
            break;
        }

        // Allocation Bitmap Entryを検索する
        if (entryType != 0x81)
        {
            continue;
        }

        found = true;

        // FirstClusterはエントリ先頭から20バイト目
        // 4バイトのリトルエンディアン値
        for (int i = 0; i < 4; ++i)
        {
            bitmapFirstCluster |=
                static_cast<uint32_t>(
                    directoryBuffer[offset + 20 + i]
                    ) << (i * 8);
        }

        // DataLengthはエントリ先頭から24バイト目
        // 8バイトのリトルエンディアン値
        for (int i = 0; i < 8; ++i)
        {
            bitmapDataLength |=
                static_cast<uint64_t>(
                    directoryBuffer[offset + 24 + i]
                    ) << (i * 8);
        }

        break;
    }

    if (!found)
    {
        std::cout
            << "Allocation Bitmap Entry not found.\n";
        return;
    }

    // ==================================================
    // 5. Bitmap情報の妥当性を確認
    // ==================================================

    if (bitmapFirstCluster < 2 ||
        static_cast<uint64_t>(bitmapFirstCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid Bitmap cluster.\n";
        return;
    }

    // Bitmapに必要なバイト数
    // 1クラスタにつき1ビット
    uint64_t requiredBytes =
        (static_cast<uint64_t>(boot.clusterCount) + 7) / 8;

    if (bitmapDataLength != requiredBytes)
    {
        std::cout
            << "Invalid Bitmap data length.\n";
        return;
    }

    // 今回は1クラスタ以内のBitmapを対象とする
    if (bitmapDataLength > bytesPerCluster)
    {
        std::cout
            << "Bitmap spans multiple clusters. "
            << "Not supported in this step.\n";
        return;
    }

    // ==================================================
    // 6. Bitmap開始位置を計算
    // ==================================================

    // クラスタ2がCluster Heapの先頭に対応する
    uint64_t bitmapByteOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(bitmapFirstCluster) - 2)
        * bytesPerCluster;

    // 読み込み範囲を確認する
    if (bitmapByteOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - bitmapByteOffset)
    {
        std::cout << "Bitmap outside volume.\n";
        return;
    }

    // ==================================================
    // 7. Allocation Bitmap本体を読み込む
    // ==================================================

    // Windowsのボリューム直接読み込みでは、
    // セクタ単位の読み込みを使用する
    //
    // Bitmap本体は1963バイトだが、
    // 実際には1クラスタ全体を読み込む
    //
    std::vector<uint8_t> bitmapBuffer(
        static_cast<size_t>(bytesPerCluster)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(bitmapByteOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Bitmap seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(bitmapBuffer.data()),
        static_cast<std::streamsize>(bitmapBuffer.size())
    );

    if (!file)
    {
        std::cout << "Bitmap read failed.\n";
        return;
    }

    // ==================================================
    // 8. 読み込み情報を表示
    // ==================================================

    std::cout << std::dec;

    std::cout
        << "Bitmap First Cluster : "
        << bitmapFirstCluster << '\n'

        << "Bitmap Data Length   : "
        << bitmapDataLength << " bytes\n"

        << "Bytes Per Cluster    : "
        << bytesPerCluster << '\n'

        << "Bitmap Start Offset  : 0x"
        << std::hex
        << std::uppercase
        << bitmapByteOffset
        << std::dec
        << '\n';

    // ==================================================
    // 9. Bitmap先頭256バイトをHEX DUMPする
    // ==================================================

    size_t bytesToDump =
        static_cast<size_t>(
            std::min<uint64_t>(bitmapDataLength, 256)
            );

    std::cout
        << "\n===== BITMAP HEX DUMP =====\n";

    for (size_t i = 0; i < bytesToDump; i += 16)
    {
        size_t lineSize =
            std::min<size_t>(16, bytesToDump - i);

        // 行の先頭アドレス
        std::cout
            << std::hex
            << std::uppercase
            << std::setw(8)
            << std::setfill('0')
            << bitmapByteOffset + i
            << " : ";

        // HEX表示
        for (size_t j = 0; j < 16; ++j)
        {
            if (j < lineSize)
            {
                std::cout
                    << std::setw(2)
                    << static_cast<unsigned>(bitmapBuffer[i + j])
                    << ' ';
            }
            else
            {
                std::cout << "   ";
            }
        }

        // ASCII表示
        std::cout << ": ";

        for (size_t j = 0; j < lineSize; ++j)
        {
            uint8_t c = bitmapBuffer[i + j];

            std::cout
                << ((c >= 0x20 && c <= 0x7E)
                    ? static_cast<char>(c)
                    : '.');
        }

        std::cout << '\n';
    }

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');

    std::cout << "Bitmap dump completed.\n";
}

// 指定クラスタのAllocation Bitmap使用状態を表示する
void ShowExFatClusterAllocation()
{
    std::cout
        << "\n===== exFAT CLUSTER ALLOCATION =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // ==================================================
    // 1. Boot Sectorの読み込み
    // ==================================================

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

    // セクタサイズとクラスタサイズの妥当性を確認
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    // セクタサイズ
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // クラスタサイズ
    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // ==================================================
    // 2. Root Directoryの開始位置
    // ==================================================

    uint32_t rootCluster =
        boot.firstClusterOfRootDirectory;

    if (rootCluster < 2 ||
        static_cast<uint64_t>(rootCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // ==================================================
    // 3. Root Directoryを読み込む
    // ==================================================

    // 今回は先頭1クラスタを検索する
    std::vector<uint8_t> directoryBuffer(
        static_cast<size_t>(bytesPerCluster)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(rootDirectoryOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Root Directory seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(directoryBuffer.data()),
        static_cast<std::streamsize>(directoryBuffer.size())
    );

    if (!file)
    {
        std::cout << "Root Directory read failed.\n";
        return;
    }

    // ==================================================
    // 4. Allocation Bitmap Entryを検索
    // ==================================================

    constexpr size_t ENTRY_SIZE = 32;

    bool found = false;

    uint32_t bitmapFirstCluster = 0;
    uint64_t bitmapDataLength = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();
        offset += ENTRY_SIZE)
    {
        uint8_t entryType = directoryBuffer[offset];

        if (entryType == 0x00)
        {
            break;
        }

        if (entryType != 0x81)
        {
            continue;
        }

        found = true;

        // FirstCluster（32ビット）
        for (int i = 0; i < 4; ++i)
        {
            bitmapFirstCluster |=
                static_cast<uint32_t>(
                    directoryBuffer[offset + 20 + i]
                    ) << (i * 8);
        }

        // DataLength（64ビット）
        for (int i = 0; i < 8; ++i)
        {
            bitmapDataLength |=
                static_cast<uint64_t>(
                    directoryBuffer[offset + 24 + i]
                    ) << (i * 8);
        }

        break;
    }

    if (!found)
    {
        std::cout << "Allocation Bitmap Entry not found.\n";
        return;
    }

    // ==================================================
    // 5. Bitmap情報の妥当性を確認
    // ==================================================

    if (bitmapFirstCluster < 2 ||
        static_cast<uint64_t>(bitmapFirstCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid Bitmap cluster.\n";
        return;
    }

    uint64_t requiredBytes =
        (static_cast<uint64_t>(boot.clusterCount) + 7) / 8;

    if (bitmapDataLength != requiredBytes)
    {
        std::cout << "Invalid Bitmap data length.\n";
        return;
    }

    // 今回はBitmapが1クラスタ以内に収まる場合に限定
    if (bitmapDataLength > bytesPerCluster)
    {
        std::cout
            << "Bitmap spans multiple clusters. "
            << "Not supported in this step.\n";
        return;
    }

    // Bitmap開始位置
    uint64_t bitmapByteOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(bitmapFirstCluster) - 2)
        * bytesPerCluster;

    if (bitmapByteOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - bitmapByteOffset)
    {
        std::cout << "Bitmap outside volume.\n";
        return;
    }

    // ==================================================
    // 6. 調査対象クラスタ番号を入力
    // ==================================================

    uint32_t clusterNumber;

    std::cout << "Input cluster number: ";

    if (!(std::cin >> clusterNumber))
    {
        std::cout << "Invalid input.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(),
            '\n'
        );
        return;
    }

    // 有効クラスタ番号は2～ClusterCount+1
    if (clusterNumber < 2 ||
        static_cast<uint64_t>(clusterNumber) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid cluster number.\n";
        return;
    }

    // ==================================================
    // 7. Bitmap内の位置を計算
    // ==================================================

    // クラスタ2がBitmapのbit 0に対応する
    uint64_t bitIndex =
        static_cast<uint64_t>(clusterNumber) - 2;

    // Bitmap内のバイト位置
    uint64_t byteIndex = bitIndex / 8;

    // バイト内のビット位置（0～7）
    uint8_t bitPosition =
        static_cast<uint8_t>(bitIndex % 8);

    if (byteIndex >= bitmapDataLength)
    {
        std::cout << "Bitmap index outside data.\n";
        return;
    }

    // 対象バイトを含むセクタの先頭位置
    uint64_t sectorIndex =
        byteIndex / bytesPerSector;

    uint64_t sectorOffset =
        bitmapByteOffset +
        sectorIndex * bytesPerSector;

    // セクタ内のバイト位置
    size_t offsetInSector =
        static_cast<size_t>(byteIndex % bytesPerSector);

    // ==================================================
    // 8. 対象セクタを読み込む
    // ==================================================

    std::vector<uint8_t> sectorBuffer(
        static_cast<size_t>(bytesPerSector)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(sectorOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Bitmap sector seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(sectorBuffer.data()),
        static_cast<std::streamsize>(sectorBuffer.size())
    );

    if (!file)
    {
        std::cout << "Bitmap sector read failed.\n";
        return;
    }

    // ==================================================
    // 9. 使用状態を判定
    // ==================================================

    uint8_t bitmapValue =
        sectorBuffer[offsetInSector];

    // 対象ビットだけを取り出す
    uint8_t mask =
        static_cast<uint8_t>(1U << bitPosition);

    bool allocated =
        (bitmapValue & mask) != 0;

    // ==================================================
    // 10. 判定結果を表示
    // ==================================================

    std::cout << std::dec;

    std::cout
        << "Cluster Number       : "
        << clusterNumber << '\n'

        << "Bitmap Byte Index    : "
        << byteIndex << '\n'

        << "Bitmap Bit Position  : "
        << static_cast<unsigned>(bitPosition)
        << '\n'

        << "Bitmap Byte Value    : 0x"
        << std::hex
        << std::uppercase
        << static_cast<unsigned>(bitmapValue)
        << std::dec
        << '\n'

        << "Allocation Status    : "
        << (allocated ? "Allocated" : "Free")
        << '\n';

    std::cout << std::nouppercase;
}


// exFAT Allocation Bitmapの使用・未使用クラスタ数を集計する
void ShowExFatAllocationSummary()
{
    std::cout
        << "\n===== exFAT ALLOCATION SUMMARY =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    // ==================================================
    // 1. Boot Sectorの読み込み
    // ==================================================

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

    // セクタサイズ・クラスタサイズを検証
    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return;
    }

    // セクタサイズ
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // クラスタサイズ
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

    // ==================================================
    // 2. Root Directoryの開始位置を計算
    // ==================================================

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

    uint64_t rootDirectoryOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(rootCluster) - 2)
        * bytesPerCluster;

    if (rootDirectoryOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - rootDirectoryOffset)
    {
        std::cout << "Root Directory outside volume.\n";
        return;
    }

    // ==================================================
    // 3. Root Directoryの読み込み
    // ==================================================

    // 今回はRoot Directoryの先頭1クラスタを検索
    std::vector<uint8_t> directoryBuffer(
        static_cast<size_t>(bytesPerCluster)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(rootDirectoryOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Root Directory seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(directoryBuffer.data()),
        static_cast<std::streamsize>(directoryBuffer.size())
    );

    if (!file)
    {
        std::cout << "Root Directory read failed.\n";
        return;
    }

    // ==================================================
    // 4. Allocation Bitmap Entryを検索
    // ==================================================

    constexpr size_t ENTRY_SIZE = 32;

    bool found = false;

    uint32_t bitmapFirstCluster = 0;
    uint64_t bitmapDataLength = 0;

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();
        offset += ENTRY_SIZE)
    {
        uint8_t entryType = directoryBuffer[offset];

        // ディレクトリ終端
        if (entryType == 0x00)
        {
            break;
        }

        // Allocation Bitmap Entry
        if (entryType != 0x81)
        {
            continue;
        }

        found = true;

        // FirstCluster（32ビット、リトルエンディアン）
        for (int i = 0; i < 4; ++i)
        {
            bitmapFirstCluster |=
                static_cast<uint32_t>(
                    directoryBuffer[offset + 20 + i]
                    ) << (i * 8);
        }

        // DataLength（64ビット、リトルエンディアン）
        for (int i = 0; i < 8; ++i)
        {
            bitmapDataLength |=
                static_cast<uint64_t>(
                    directoryBuffer[offset + 24 + i]
                    ) << (i * 8);
        }

        break;
    }

    if (!found)
    {
        std::cout
            << "Allocation Bitmap Entry not found.\n";
        return;
    }

    // ==================================================
    // 5. Bitmap情報の妥当性確認
    // ==================================================

    if (bitmapFirstCluster < 2 ||
        static_cast<uint64_t>(bitmapFirstCluster) >=
        static_cast<uint64_t>(boot.clusterCount) + 2)
    {
        std::cout << "Invalid Bitmap cluster.\n";
        return;
    }

    // 1クラスタにつき1ビット必要
    // 端数は切り上げる
    uint64_t requiredBytes =
        (static_cast<uint64_t>(boot.clusterCount) + 7) / 8;

    if (bitmapDataLength != requiredBytes)
    {
        std::cout << "Invalid Bitmap data length.\n";
        return;
    }

    // 今回は1クラスタ以内のBitmapに限定
    if (bitmapDataLength > bytesPerCluster)
    {
        std::cout
            << "Bitmap spans multiple clusters. "
            << "Not supported in this step.\n";
        return;
    }

    // ==================================================
    // 6. Bitmap開始位置を計算
    // ==================================================

    uint64_t bitmapByteOffset =
        clusterHeapOffset +
        (static_cast<uint64_t>(bitmapFirstCluster) - 2)
        * bytesPerCluster;

    if (bitmapByteOffset >= volumeBytes ||
        bytesPerCluster > volumeBytes - bitmapByteOffset)
    {
        std::cout << "Bitmap outside volume.\n";
        return;
    }

    // ==================================================
    // 7. Allocation Bitmap全体を読み込む
    // ==================================================

    // Windowsのボリューム直接読み込みに合わせて
    // 1クラスタ単位で読み込む
    std::vector<uint8_t> bitmapBuffer(
        static_cast<size_t>(bytesPerCluster)
    );

    file.clear();

    file.seekg(
        static_cast<std::streamoff>(bitmapByteOffset),
        std::ios::beg
    );

    if (!file)
    {
        std::cout << "Bitmap seek failed.\n";
        return;
    }

    file.read(
        reinterpret_cast<char*>(bitmapBuffer.data()),
        static_cast<std::streamsize>(bitmapBuffer.size())
    );

    if (!file)
    {
        std::cout << "Bitmap read failed.\n";
        return;
    }

    // ==================================================
    // 8. 使用クラスタ数を集計
    // ==================================================

    uint64_t allocatedClusters = 0;

    // 実際に存在するクラスタ数だけを調べる
    // 最終バイトの余剰ビットは集計しない
    for (uint64_t bitIndex = 0;
        bitIndex < boot.clusterCount;
        ++bitIndex)
    {
        // Bitmap内のバイト位置
        uint64_t byteIndex = bitIndex / 8;

        // バイト内のビット位置
        uint8_t bitPosition =
            static_cast<uint8_t>(bitIndex % 8);

        // 対象ビットのマスク
        uint8_t mask =
            static_cast<uint8_t>(1U << bitPosition);

        // bit=1なら使用中
        if ((bitmapBuffer[static_cast<size_t>(byteIndex)]
            & mask) != 0)
        {
            ++allocatedClusters;
        }
    }

    // ==================================================
    // 9. 未使用クラスタ数と容量を計算
    // ==================================================

    uint64_t totalClusters = boot.clusterCount;

    uint64_t freeClusters =
        totalClusters - allocatedClusters;

    // Cluster Heap全体の容量
    uint64_t totalBytes =
        totalClusters * bytesPerCluster;

    // 使用容量
    uint64_t allocatedBytes =
        allocatedClusters * bytesPerCluster;

    // 空き容量
    uint64_t freeBytes =
        freeClusters * bytesPerCluster;

    // 使用率（百分率）
    double usagePercent =
        static_cast<double>(allocatedClusters)
        * 100.0
        / static_cast<double>(totalClusters);

    // ==================================================
    // 10. 集計結果を表示
    // ==================================================

    std::cout << std::dec;

    std::cout
        << "Total Clusters      : "
        << totalClusters << '\n'

        << "Allocated Clusters  : "
        << allocatedClusters << '\n'

        << "Free Clusters       : "
        << freeClusters << '\n'

        << "Bytes Per Cluster   : "
        << bytesPerCluster << '\n'

        << "Total Data Bytes    : "
        << totalBytes << '\n'

        << "Allocated Bytes     : "
        << allocatedBytes << '\n'

        << "Free Bytes          : "
        << freeBytes << '\n'

        << "Usage Percent       : "
        << std::fixed
        << std::setprecision(2)
        << usagePercent
        << " %\n";

    // 表示設定を元に戻す
    std::cout
        << std::defaultfloat
        << std::setprecision(6);

    std::cout
        << "Allocation summary completed.\n";
}

// ============================================================
// STEP 6-1
// exFAT Root DirectoryのFATクラスタチェーンを取得して表示する
//
// 1. Boot Sectorを読み込む
// 2. Root Directoryの開始クラスタを取得する
// 3. FATエントリを参照して次のクラスタを取得する
// 4. EOCまでクラスタチェーンを追跡する
// 5. 不正クラスタ・循環を検出する
// ============================================================

void ShowExFatRootDirectoryClusterChain()
{
    std::cout
        << "\n===== exFAT ROOT DIRECTORY CLUSTER CHAIN =====\n";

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
    // 3. Boot Sectorのパラメータを確認する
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

    // FATの開始バイト位置
    uint64_t fatOffset =
        static_cast<uint64_t>(boot.fatOffset)
        * bytesPerSector;

    // FATのサイズ（バイト）
    uint64_t fatLengthBytes =
        static_cast<uint64_t>(boot.fatLength)
        * bytesPerSector;

    // ボリューム全体のバイト数
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // 有効クラスタ番号の上限（この値は含まない）
    uint64_t maxClusterExclusive =
        static_cast<uint64_t>(boot.clusterCount) + 2;

    // FAT領域がボリューム内にあることを確認する
    if (fatOffset >= volumeBytes ||
        fatLengthBytes > volumeBytes - fatOffset ||
        fatLengthBytes < maxClusterExclusive * 4)
    {
        std::cout << "Invalid FAT region.\n";
        return;
    }

    // --------------------------------------------------------
    // 4. Root Directoryの開始クラスタを取得する
    // --------------------------------------------------------

    uint32_t currentCluster =
        boot.firstClusterOfRootDirectory;

    if (currentCluster < 2 ||
        static_cast<uint64_t>(currentCluster) >=
        maxClusterExclusive)
    {
        std::cout << "Invalid root cluster.\n";
        return;
    }

    std::cout
        << "Root Directory Start Cluster : "
        << currentCluster << '\n'

        << "Bytes Per Cluster : "
        << bytesPerCluster << '\n'

        << "FAT Start Offset : 0x"
        << std::hex
        << std::uppercase
        << fatOffset
        << std::dec
        << '\n';

    // --------------------------------------------------------
    // 5. FATクラスタチェーンを追跡する
    // --------------------------------------------------------

    // 訪問済みクラスタを記録して循環を検出する
    std::unordered_set<uint32_t> visitedClusters;

    uint64_t clusterCount = 0;

    while (true)
    {
        // クラスタ番号の妥当性を確認する
        if (currentCluster < 2 ||
            static_cast<uint64_t>(currentCluster) >=
            maxClusterExclusive)
        {
            std::cout << "Invalid cluster number.\n";
            return;
        }

        // 同じクラスタを再訪問した場合は循環
        if (!visitedClusters.insert(currentCluster).second)
        {
            std::cout << "FAT chain loop detected.\n";
            return;
        }

        // ----------------------------------------------------
        // 6. クラスタのデータ開始位置を計算する
        // ----------------------------------------------------

        // exFATではクラスタ2がCluster Heapの先頭
        //
        // DataOffset =
        // ClusterHeapOffset +
        // (ClusterNumber - 2) * BytesPerCluster
        //
        uint64_t dataOffset =
            clusterHeapOffset +
            (static_cast<uint64_t>(currentCluster) - 2)
            * bytesPerCluster;

        if (dataOffset >= volumeBytes ||
            bytesPerCluster > volumeBytes - dataOffset)
        {
            std::cout << "Cluster outside volume.\n";
            return;
        }

        ++clusterCount;

        std::cout
            << "\nCluster Number : "
            << currentCluster
            << '\n'

            << "Data Offset : 0x"
            << std::hex
            << std::uppercase
            << dataOffset
            << std::dec
            << '\n';

        // ----------------------------------------------------
        // 7. FATエントリの位置を計算する
        // ----------------------------------------------------

        // exFATのFATエントリは1個4バイト
        //
        // FATEntryOffset =
        // FATStartOffset + ClusterNumber * 4
        //
        uint64_t entryOffset =
            static_cast<uint64_t>(currentCluster) * 4;

        if (entryOffset > fatLengthBytes ||
            fatLengthBytes - entryOffset < 4)
        {
            std::cout << "FAT entry outside FAT region.\n";
            return;
        }

        uint64_t fatEntryPosition =
            fatOffset + entryOffset;

        // ----------------------------------------------------
        // 8. FATエントリを読み込む
        // ----------------------------------------------------

        // FATエントリを含むセクタの先頭位置
        uint64_t sectorStart =
            (fatEntryPosition / bytesPerSector)
            * bytesPerSector;

        // セクタ内のFATエントリ位置
        size_t offsetInSector =
            static_cast<size_t>(
                fatEntryPosition - sectorStart);

        // Windowsのボリューム直接読み込みを考慮し、
        // 1セクタ全体を読み込む
        std::vector<uint8_t> sectorBuffer(
            static_cast<size_t>(bytesPerSector)
        );

        file.clear();

        file.seekg(
            static_cast<std::streamoff>(sectorStart),
            std::ios::beg
        );

        if (!file)
        {
            std::cout << "FAT seek failed.\n";
            return;
        }

        file.read(
            reinterpret_cast<char*>(sectorBuffer.data()),
            static_cast<std::streamsize>(sectorBuffer.size())
        );

        if (!file)
        {
            std::cout << "FAT read failed.\n";
            return;
        }

        // ----------------------------------------------------
        // 9. 次のクラスタ番号を取得する
        // ----------------------------------------------------

        // FATエントリはリトルエンディアンの32ビット値
        uint32_t nextCluster =
            static_cast<uint32_t>(
                sectorBuffer[offsetInSector]) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 1]) << 8) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 2]) << 16) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 3]) << 24);

        std::cout
            << "FAT[" << currentCluster << "] = 0x"
            << std::hex
            << std::uppercase
            << nextCluster
            << std::dec
            << '\n';

        // ----------------------------------------------------
        // 10. EOCを判定する
        // ----------------------------------------------------

        // exFATのEOCは0xFFFFFFFF
        if (nextCluster == 0xFFFFFFFF)
        {
            std::cout << "\nEnd of chain.\n";
            break;
        }

        // 空きクラスタ
        if (nextCluster == 0x00000000)
        {
            std::cout
                << "Free cluster encountered.\n";
            return;
        }

        // 不正クラスタ番号
        if (nextCluster < 2 ||
            static_cast<uint64_t>(nextCluster) >=
            maxClusterExclusive)
        {
            std::cout
                << "Invalid next cluster.\n";
            return;
        }

        // 次のクラスタへ進む
        currentCluster = nextCluster;
    }

    // --------------------------------------------------------
    // 11. 取得結果を表示する
    // --------------------------------------------------------

    std::cout
        << "\nTotal Root Directory Clusters : "
        << clusterCount
        << '\n';

    // 表示形式を元に戻す
    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ');
}


// ============================================================
// STEP 6-2
// exFAT Root Directoryの複数クラスタ読み込み
//
// 1. Boot Sectorを読み込む
// 2. Root Directoryの開始クラスタを取得
// 3. クラスタデータを読み込む
// 4. FATエントリから次のクラスタを取得
// 5. EOCまで繰り返す
// 6. 全クラスタのデータをbufferに格納
//
// 成功 : true
// 失敗 : false
// ============================================================

bool ReadExFatRootDirectoryClusters(
    std::vector<uint8_t>& buffer,
    std::vector<uint32_t>& clusterChain)
{
    // 呼び出し元に古いデータを残さない
    buffer.clear();
    clusterChain.clear();

    // --------------------------------------------------------
    // 1. ボリュームを開く
    // --------------------------------------------------------

    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return false;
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
        return false;
    }

    // exFAT識別文字列とBoot Sector署名を確認する
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0 ||
        boot.bootSectorSignature != 0xAA55)
    {
        std::cout << "Invalid exFAT Boot Sector.\n";
        return false;
    }

    // --------------------------------------------------------
    // 3. パラメータの妥当性確認
    // --------------------------------------------------------

    if (boot.bytesPerSectorShift < 9 ||
        boot.bytesPerSectorShift > 12 ||
        boot.sectorsPerClusterShift >
        25 - boot.bytesPerSectorShift ||
        boot.clusterCount == 0)
    {
        std::cout << "Invalid exFAT parameters.\n";
        return false;
    }

    // セクタサイズ
    uint64_t bytesPerSector =
        1ULL << boot.bytesPerSectorShift;

    // クラスタサイズ
    uint64_t bytesPerCluster =
        bytesPerSector *
        (1ULL << boot.sectorsPerClusterShift);

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset =
        static_cast<uint64_t>(boot.clusterHeapOffset)
        * bytesPerSector;

    // FATの開始バイト位置
    uint64_t fatOffset =
        static_cast<uint64_t>(boot.fatOffset)
        * bytesPerSector;

    // FAT領域のサイズ
    uint64_t fatLengthBytes =
        static_cast<uint64_t>(boot.fatLength)
        * bytesPerSector;

    // ボリューム全体のバイト数
    uint64_t volumeBytes =
        boot.volumeLength * bytesPerSector;

    // 有効クラスタ番号の上限（この値は含まない）
    uint64_t maxClusterExclusive =
        static_cast<uint64_t>(boot.clusterCount) + 2;

    // FAT領域の範囲を確認
    if (fatOffset >= volumeBytes ||
        fatLengthBytes > volumeBytes - fatOffset ||
        fatLengthBytes < maxClusterExclusive * 4)
    {
        std::cout << "Invalid FAT region.\n";
        return false;
    }

    // --------------------------------------------------------
    // 4. Root Directory開始クラスタ
    // --------------------------------------------------------

    uint32_t currentCluster =
        boot.firstClusterOfRootDirectory;

    if (currentCluster < 2 ||
        static_cast<uint64_t>(currentCluster) >=
        maxClusterExclusive)
    {
        std::cout << "Invalid root cluster.\n";
        return false;
    }

    // 循環検出用
    std::unordered_set<uint32_t> visitedClusters;

    // FATエントリ読み込み用のセクタバッファ
    std::vector<uint8_t> sectorBuffer(
        static_cast<size_t>(bytesPerSector)
    );

    // --------------------------------------------------------
    // 5. クラスタチェーンをたどる
    // --------------------------------------------------------

    while (true)
    {
        // クラスタ番号の範囲を確認
        if (currentCluster < 2 ||
            static_cast<uint64_t>(currentCluster) >=
            maxClusterExclusive)
        {
            std::cout << "Invalid cluster number.\n";
            return false;
        }

        // 同じクラスタを再訪問した場合は循環
        if (!visitedClusters.insert(currentCluster).second)
        {
            std::cout << "FAT chain loop detected.\n";
            return false;
        }

        // ----------------------------------------------------
        // 6. クラスタデータの開始位置
        // ----------------------------------------------------

        // クラスタ2がCluster Heapの先頭
        //
        // DataOffset =
        // ClusterHeapOffset +
        // (ClusterNumber - 2) * BytesPerCluster
        //
        uint64_t dataOffset =
            clusterHeapOffset +
            (static_cast<uint64_t>(currentCluster) - 2)
            * bytesPerCluster;

        // 読み込み範囲がボリューム内か確認
        if (dataOffset >= volumeBytes ||
            bytesPerCluster > volumeBytes - dataOffset)
        {
            std::cout << "Cluster outside volume.\n";
            return false;
        }

        // ----------------------------------------------------
        // 7. クラスタデータを読み込む
        // ----------------------------------------------------

        std::vector<uint8_t> clusterBuffer(
            static_cast<size_t>(bytesPerCluster)
        );

        file.clear();

        file.seekg(
            static_cast<std::streamoff>(dataOffset),
            std::ios::beg
        );

        if (!file)
        {
            std::cout << "Cluster seek failed.\n";
            return false;
        }

        file.read(
            reinterpret_cast<char*>(clusterBuffer.data()),
            static_cast<std::streamsize>(clusterBuffer.size())
        );

        if (!file)
        {
            std::cout << "Cluster read failed.\n";
            return false;
        }

        // ----------------------------------------------------
        // 8. 読み込んだクラスタを連結する
        // ----------------------------------------------------

        // Root Directory全体を1つの連続バッファに格納する
        buffer.insert(
            buffer.end(),
            clusterBuffer.begin(),
            clusterBuffer.end()
        );

        // 実際に読み込んだクラスタ番号を保存する
        clusterChain.push_back(currentCluster);

        // ----------------------------------------------------
        // 9. FATエントリの位置を計算する
        // ----------------------------------------------------

        // FATエントリは1クラスタにつき4バイト
        uint64_t entryOffset =
            static_cast<uint64_t>(currentCluster) * 4;

        if (entryOffset > fatLengthBytes ||
            fatLengthBytes - entryOffset < 4)
        {
            std::cout << "FAT entry outside FAT region.\n";
            return false;
        }

        uint64_t fatEntryPosition =
            fatOffset + entryOffset;

        // FATエントリを含むセクタの先頭
        uint64_t sectorStart =
            (fatEntryPosition / bytesPerSector)
            * bytesPerSector;

        // セクタ内のFATエントリ位置
        size_t offsetInSector =
            static_cast<size_t>(
                fatEntryPosition - sectorStart);

        // ----------------------------------------------------
        // 10. FATエントリを読み込む
        // ----------------------------------------------------

        file.clear();

        file.seekg(
            static_cast<std::streamoff>(sectorStart),
            std::ios::beg
        );

        if (!file)
        {
            std::cout << "FAT seek failed.\n";
            return false;
        }

        file.read(
            reinterpret_cast<char*>(sectorBuffer.data()),
            static_cast<std::streamsize>(sectorBuffer.size())
        );

        if (!file)
        {
            std::cout << "FAT read failed.\n";
            return false;
        }

        // ----------------------------------------------------
        // 11. 次のクラスタ番号を取得
        // ----------------------------------------------------

        uint32_t nextCluster =
            static_cast<uint32_t>(
                sectorBuffer[offsetInSector]) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 1]) << 8) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 2]) << 16) |
            (static_cast<uint32_t>(
                sectorBuffer[offsetInSector + 3]) << 24);

        // ----------------------------------------------------
        // 12. EOCを判定
        // ----------------------------------------------------

        if (nextCluster == 0xFFFFFFFF)
        {
            break;
        }

        // 空きクラスタ
        if (nextCluster == 0x00000000)
        {
            std::cout << "Free cluster encountered.\n";
            return false;
        }

        // 不正クラスタ
        if (nextCluster < 2 ||
            static_cast<uint64_t>(nextCluster) >=
            maxClusterExclusive)
        {
            std::cout << "Invalid next cluster.\n";
            return false;
        }

        // 次のクラスタへ進む
        currentCluster = nextCluster;
    }

    return true;
}

// ============================================================
// STEP 6-2
// Root Directory複数クラスタ読み込みの動作確認
// ============================================================

void ShowExFatRootDirectoryClusters()
{
    std::cout
        << "\n===== exFAT ROOT DIRECTORY CLUSTER READ =====\n";

    std::vector<uint8_t> buffer;
    std::vector<uint32_t> clusterChain;

    // Root Directory全体を読み込む
    if (!ReadExFatRootDirectoryClusters(
        buffer,
        clusterChain))
    {
        std::cout
            << "Root Directory cluster read failed.\n";
        return;
    }

    // 読み込んだクラスタ数
    std::cout
        << "Total Clusters : "
        << clusterChain.size()
        << '\n';

    // 読み込んだ総バイト数
    std::cout
        << "Total Bytes : "
        << buffer.size()
        << '\n';

    // 読み込んだクラスタ番号を表示
    std::cout
        << "\nCluster Chain : ";

    for (size_t i = 0; i < clusterChain.size(); ++i)
    {
        std::cout << clusterChain[i];

        if (i + 1 < clusterChain.size())
        {
            std::cout << " -> ";
        }
    }

    std::cout << "\n";

    // 先頭32バイトを表示する
    std::cout
        << "\nFirst 32 Bytes :\n";

    size_t bytesToDump =
        std::min<size_t>(32, buffer.size());

    for (size_t i = 0; i < bytesToDump; ++i)
    {
        if (i % 16 == 0)
        {
            std::cout << '\n';
        }

        std::cout
            << std::hex
            << std::uppercase
            << std::setw(2)
            << std::setfill('0')
            << static_cast<unsigned>(buffer[i])
            << ' ';
    }

    std::cout
        << std::dec
        << std::nouppercase
        << std::setfill(' ')
        << "\n\nRoot Directory read completed.\n";
}