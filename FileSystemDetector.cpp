#include "FileSystemDetector.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Boot Sectorを読み取り、ファイルシステムを判定する
FileSystemType FileSystemDetector::Detect(std::istream& file)
{
    std::array<uint8_t, 512> bootSector{};

    // ストリームの状態を初期化する
    file.clear();

    // ボリューム先頭に移動する
    file.seekg(0, std::ios::beg);

    if (!file)
    {
        return FileSystemType::Unknown;
    }

    // Boot Sectorを読み込む
    file.read(
        reinterpret_cast<char*>(bootSector.data()),
        bootSector.size()
    );

    if (!file)
    {
        return FileSystemType::Unknown;
    }

    // Boot Sectorの署名を確認する
    if (bootSector[510] != 0x55 ||
        bootSector[511] != 0xAA)
    {
        return FileSystemType::Unknown;
    }

    // exFATの判定
    // オフセット3から8バイトに "EXFAT   " が格納される
    if (std::memcmp(
        &bootSector[3],
        "EXFAT   ",
        8) == 0)
    {
        // exFATのMustBeZero領域を確認する
        for (size_t i = 11; i < 64; ++i)
        {
            if (bootSector[i] != 0)
            {
                return FileSystemType::Unknown;
            }
        }

        return FileSystemType::exFAT;
    }

    // FAT32の判定
    // FAT32のファイルシステム識別文字列はオフセット82
    if (std::memcmp(
        &bootSector[82],
        "FAT32   ",
        8) == 0)
    {
        // 基本的なBPB整合性を確認する
        const uint16_t bytesPerSector =
            static_cast<uint16_t>(bootSector[11]) |
            (static_cast<uint16_t>(bootSector[12]) << 8);

        const uint8_t sectorsPerCluster = bootSector[13];

        const uint16_t reservedSectors =
            static_cast<uint16_t>(bootSector[14]) |
            (static_cast<uint16_t>(bootSector[15]) << 8);

        const uint8_t numberOfFats = bootSector[16];

        const uint16_t rootEntryCount =
            static_cast<uint16_t>(bootSector[17]) |
            (static_cast<uint16_t>(bootSector[18]) << 8);

        const uint16_t fatSize16 =
            static_cast<uint16_t>(bootSector[22]) |
            (static_cast<uint16_t>(bootSector[23]) << 8);

        if ((bytesPerSector == 512 ||
            bytesPerSector == 1024 ||
            bytesPerSector == 2048 ||
            bytesPerSector == 4096) &&
            sectorsPerCluster != 0 &&
            (sectorsPerCluster & (sectorsPerCluster - 1)) == 0 &&
            reservedSectors != 0 &&
            numberOfFats != 0 &&
            rootEntryCount == 0 &&
            fatSize16 == 0)
        {
            return FileSystemType::FAT32;
        }
    }

    return FileSystemType::Unknown;
}

// 判定結果を文字列に変換する
const char* FileSystemDetector::ToString(FileSystemType type)
{
    switch (type)
    {
    case FileSystemType::FAT32:
        return "FAT32";

    case FileSystemType::exFAT:
        return "exFAT";

    default:
        return "Unknown";
    }
}