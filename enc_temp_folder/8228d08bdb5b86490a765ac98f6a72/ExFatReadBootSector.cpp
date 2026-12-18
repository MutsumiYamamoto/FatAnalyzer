#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

#include "ExFatReadBootSector.h"
#include "FatReadBootSector.h"

// exFAT Boot Sectorを読み込んで表示する
void ReadExFatBootSector()
{
    std::cout
        << "\n===== exFAT BOOT SECTOR =====\n";

    // 解析対象の論理ドライブを開く
    std::ifstream file(
        R"(\\.\D:)",
        std::ios::in | std::ios::binary
    );

    if (!file.is_open())
    {
        std::cout
            << "Drive open failed."
            << std::endl;
        return;
    }

    // Boot Sector格納用構造体
    exFATBootSector boot{};

    // ボリューム先頭へ移動
    file.seekg(0, std::ios::beg);

    // Boot Sectorを512バイト読み込む
    file.read(
        reinterpret_cast<char*>(&boot),
        sizeof(boot)
    );

    if (!file)
    {
        std::cout
            << "Boot Sector read failed."
            << std::endl;
        return;
    }

    // exFAT識別文字列を確認
    if (std::memcmp(
        boot.fileSystemName,
        "EXFAT   ",
        8) != 0)
    {
        std::cout
            << "This volume is not exFAT."
            << std::endl;
        return;
    }

    // Boot Sector署名を確認
    if (boot.bootSectorSignature != 0xAA55)
    {
        std::cout
            << "Invalid Boot Sector signature."
            << std::endl;
        return;
    }

    // セクターサイズとクラスタサイズの設定を検証
    if (boot.bytesPerSectorShift < 9 ||     //1セクターのバイト数が512より小さい
        boot.bytesPerSectorShift > 12 ||    //1セクターのバイト数が4096より大きい
        boot.sectorsPerClusterShift > 25 - boot.bytesPerSectorShift)
            //1クラスタ当たりのセクター数と1セクターのバイト数の合計が25を超える
    {
        std::cout
            << "Invalid sector or cluster size."
            << std::endl;
        return;
    }

    uint32_t bytesPerSector =
        1U << boot.bytesPerSectorShift;

    uint32_t sectorsPerCluster =
        1U << boot.sectorsPerClusterShift;

    uint64_t bytesPerCluster =
        static_cast<uint64_t>(bytesPerSector)
        * sectorsPerCluster;

    // 表示形式を10進数に設定
    std::cout << std::dec;

    std::cout
        << "JumpBoot                  : "
        << boot.jumpBoot
        << '\n'

        << "File System Name          : "
        << std::string(boot.fileSystemName, 8)
        << '\n'

        << "Partition Offset          : "
        << boot.partitionOffset
        << '\n'

        << "Volume Length             : "
        << boot.volumeLength
        << '\n'

        << "FAT Offset                : "
        << boot.fatOffset
        << '\n'

        << "FAT Length                : "
        << boot.fatLength
        << '\n'

        << "Cluster Heap Offset       : "
        << boot.clusterHeapOffset
        << '\n'

        << "Cluster Count             : "
        << boot.clusterCount
        << '\n'

        << "Root Directory Cluster    : "
        << boot.firstClusterOfRootDirectory
        << '\n'

        << "Volume Serial Number      : 0x"
        << std::hex
        << std::uppercase
        << boot.volumeSerialNumber
        << std::dec
        << '\n'

        << "File System Revision      : "
        << static_cast<unsigned>(
            boot.fileSystemRevision >> 8)
        << "."
        << static_cast<unsigned>(
            boot.fileSystemRevision & 0xFF)
        << '\n'

        << "Volume Flags              : 0x"
        << std::hex
        << boot.volumeFlags
        << std::dec
        << '\n'

        << "Bytes Per Sector Shift    : "
        << static_cast<unsigned>(
            boot.bytesPerSectorShift)
        << '\n'

        << "Sectors Per Cluster Shift : "
        << static_cast<unsigned>(
            boot.sectorsPerClusterShift)
        << '\n'

        << "Bytes Per Sector          : "
        << bytesPerSector
        << '\n'

        << "Sectors Per Cluster       : "
        << sectorsPerCluster
        << '\n'

        << "Bytes Per Cluster         : "
        << bytesPerCluster
        << '\n'

        << "Number Of FATs            : "
        << static_cast<unsigned>(
            boot.numberOfFats)
        << '\n'

        << "Drive Select              : "
        << static_cast<unsigned>(
            boot.driveSelect)
        << '\n'

        << "Percent In Use            : "
        << static_cast<unsigned>(
            boot.percentInUse)
        << '\n'

        << "Boot Sector Signature     : 0x"
        << std::hex
        << boot.bootSectorSignature
        << std::dec
        << std::nouppercase
        << std::endl;
}