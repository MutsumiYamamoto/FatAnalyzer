#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

#include "ExFatReadFileByName.h"

#include "FatReadBootSector.h"
#include "ExFatDirectoryEntry.h"
#include "ExFatReadDirectoryClusters.h"

#include "DiskReader.h"
#include "HexDump.h"



namespace
{
    constexpr const char* DRIVE_PATH = R"(\\.\D:)";
    constexpr size_t ENTRY_SIZE = 32;
    constexpr int MAX_DEPTH = 32;
    constexpr uint64_t MAX_DUMP_BYTES = 4096;

    struct FileInfo
    {
        std::string path;
        uint32_t firstCluster = 0;
        uint64_t dataLength = 0;
        uint64_t validDataLength = 0;
        bool noFatChain = false;
    };

    struct VolumeInfo
    {
        uint64_t bytesPerCluster = 0;
        uint64_t clusterHeapOffset = 0;
        uint64_t fatOffset = 0;
        uint64_t fatLength = 0;
        uint64_t volumeBytes = 0;
        uint64_t maxClusterExclusive = 0;
        uint32_t rootCluster = 0;
        // Boot Sectorから取得したセクターサイズ
        uint64_t bytesPerSector = 0;
    };

    // --------------------------------------------------------
    // UTF-16コードポイントをUTF-8へ変換する
    // --------------------------------------------------------
    void AppendUtf8(std::string& output, uint32_t cp)
    {
        if (cp <= 0x7F)
        {
            output.push_back(static_cast<char>(cp));
        }
        else if (cp <= 0x7FF)
        {
            output.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            output.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else if (cp <= 0xFFFF)
        {
            output.push_back(static_cast<char>(0xE0 | (cp >> 12)));
            output.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
        else
        {
            output.push_back(static_cast<char>(0xF0 | (cp >> 18)));
            output.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
            output.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
        }
    }

    std::string ToUtf8(const std::u16string& input)
    {
        std::string output;

        for (size_t i = 0; i < input.size(); ++i)
        {
            uint32_t cp = input[i];

            if (cp >= 0xD800 && cp <= 0xDBFF)
            {
                if (i + 1 >= input.size())
                    return "";

                uint32_t low = input[++i];

                if (low < 0xDC00 || low > 0xDFFF)
                    return "";

                cp = 0x10000 +
                    ((cp - 0xD800) << 10) +
                    (low - 0xDC00);
            }
            else if (cp >= 0xDC00 && cp <= 0xDFFF)
            {
                return "";
            }

            AppendUtf8(output, cp);
        }

        return output;
    }

    // --------------------------------------------------------
    // 入力パスの区切り文字を統一する
    // --------------------------------------------------------
    std::string NormalizePath(std::string path)
    {
        std::replace(path.begin(), path.end(), '\\', '/');

        while (!path.empty() && path.front() == '/')
            path.erase(path.begin());

        return path;
    }

    // --------------------------------------------------------
    // Boot Sectorから必要なボリューム情報を取得する
    // --------------------------------------------------------
    bool ReadVolumeInfo(
        std::ifstream& file,
        VolumeInfo& info)
    {
        exFATBootSector boot{};

        file.clear();
        file.seekg(0, std::ios::beg);

        if (!file)
            return false;

        file.read(
            reinterpret_cast<char*>(&boot),
            sizeof(boot));

        if (!file)
            return false;

        if (std::memcmp(
            boot.fileSystemName, "EXFAT   ", 8) != 0 ||
            boot.bootSectorSignature != 0xAA55 ||
            boot.bytesPerSectorShift < 9 ||
            boot.bytesPerSectorShift > 12 ||
            boot.sectorsPerClusterShift >
            25 - boot.bytesPerSectorShift ||
            boot.clusterCount == 0 ||
            boot.fatLength == 0 ||
            boot.volumeLength == 0)
        {
            return false;
        }

        uint64_t bytesPerSector =
            1ULL << boot.bytesPerSectorShift;

        // 物理ディスク読み取り時のセクター境界計算に使用
        info.bytesPerSector = bytesPerSector;

        info.bytesPerCluster =
            bytesPerSector *
            (1ULL << boot.sectorsPerClusterShift);

        info.clusterHeapOffset =
            static_cast<uint64_t>(boot.clusterHeapOffset) *
            bytesPerSector;

        info.fatOffset =
            static_cast<uint64_t>(boot.fatOffset) *
            bytesPerSector;

        info.fatLength =
            static_cast<uint64_t>(boot.fatLength) *
            bytesPerSector;

        info.volumeBytes =
            boot.volumeLength * bytesPerSector;

        info.maxClusterExclusive =
            static_cast<uint64_t>(boot.clusterCount) + 2;

        info.rootCluster =
            boot.firstClusterOfRootDirectory;

        // FAT領域とクラスタ領域の基本的な範囲確認
        if (info.fatOffset >= info.volumeBytes ||
            info.fatLength >
            info.volumeBytes - info.fatOffset ||
            info.fatLength <
            info.maxClusterExclusive * 4 ||
            info.clusterHeapOffset >= info.volumeBytes ||
            info.rootCluster < 2 ||
            info.rootCluster >= info.maxClusterExclusive)
        {
            return false;
        }

        return true;
    }

    // --------------------------------------------------------
    // ディレクトリ内のファイルを再帰検索する
    //
    // ルートはFATチェーン方式で読み取る。
    // サブディレクトリはStream Extensionの情報を使用。
    // --------------------------------------------------------
    bool FindFileRecursive(
        uint32_t cluster,
        uint64_t length,
        bool noFatChain,
        const std::string& currentPath,
        const std::string& targetPath,
        std::unordered_set<uint32_t>& visited,
        FileInfo& result,
        int depth)
    {
        if (depth > MAX_DEPTH || cluster < 2)
            return false;

        if (!visited.insert(cluster).second)
            return false;

        ExFatDirectoryData directory;

        if (!ReadExFatDirectoryClusters(
            cluster,
            length,
            noFatChain,
            directory))
        {
            return false;
        }

        const auto& buffer = directory.buffer;

        for (size_t offset = 0;
            offset + ENTRY_SIZE <= buffer.size();)
        {
            uint8_t type = buffer[offset];

            if (type == 0x00)
                break;

            if (type != EXFAT_ENTRY_FILE)
            {
                offset += ENTRY_SIZE;
                continue;
            }

            ExFatFileDirectoryEntry fileEntry{};

            std::memcpy(
                &fileEntry,
                buffer.data() + offset,
                sizeof(fileEntry));

            size_t count = fileEntry.secondaryCount;
            size_t remaining =
                (buffer.size() - offset) / ENTRY_SIZE;

            if (count < 2 || count >= remaining)
                return false;

            size_t nextOffset =
                offset + (count + 1) * ENTRY_SIZE;

            size_t streamOffset = offset + ENTRY_SIZE;

            if (buffer[streamOffset] != EXFAT_ENTRY_STREAM)
            {
                offset = nextOffset;
                continue;
            }

            ExFatStreamExtensionEntry stream{};

            std::memcpy(
                &stream,
                buffer.data() + streamOffset,
                sizeof(stream));

            std::u16string utf16Name;

            for (size_t i = 2; i <= count; ++i)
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
                    if (utf16Name.size() >= stream.nameLength)
                        break;

                    utf16Name.push_back(
                        static_cast<char16_t>(
                            nameEntry.fileName[j]));
                }
            }

            offset = nextOffset;

            if (utf16Name.size() != stream.nameLength)
                continue;

            std::string name = ToUtf8(utf16Name);

            if (name.empty())
                continue;

            std::string fullPath =
                currentPath.empty()
                ? name
                : currentPath + "/" + name;

            bool isDirectory =
                (fileEntry.fileAttributes &
                    EXFAT_ATTR_DIRECTORY) != 0;

            bool childNoFatChain =
                (stream.generalSecondaryFlags &
                    EXFAT_NO_FAT_CHAIN) != 0;

            // ファイル名とパスが一致した場合
            if (!isDirectory && fullPath == targetPath)
            {
                result.path = fullPath;
                result.firstCluster = stream.firstCluster;
                result.dataLength = stream.dataLength;
                result.validDataLength = stream.validDataLength;
                result.noFatChain = childNoFatChain;

                return true;
            }

            // サブディレクトリを再帰検索する
            if (isDirectory)
            {
                if (FindFileRecursive(
                    stream.firstCluster,
                    stream.dataLength,
                    childNoFatChain,
                    fullPath,
                    targetPath,
                    visited,
                    result,
                    depth + 1))
                {
                    return true;
                }
            }
        }

        return false;
    }

    // --------------------------------------------------------
    // FATエントリをリトルエンディアンで取得する
    // --------------------------------------------------------
    bool ReadNextCluster(
        std::ifstream& file,
        const VolumeInfo& volume,
        uint32_t cluster,
        uint32_t& next)
    {
        if (cluster < 2 ||
            cluster >= volume.maxClusterExclusive)
            return false;

        uint64_t entryOffset =
            static_cast<uint64_t>(cluster) * 4;

        if (entryOffset > volume.fatLength ||
            volume.fatLength - entryOffset < 4)
            return false;

        uint8_t bytes[4]{};


        // ============================================================
        // 既存のReadExFatEntry()と同じ先行読み取り処理
        //
        // FAT領域の先頭4バイトを一度読み込んでから、
        // 指定クラスタのFATエントリを読み取る。
        // ============================================================

        uint32_t dummy = 0;

        file.clear();

        file.seekg(
            static_cast<std::streamoff>(volume.fatOffset),
            std::ios::beg);

        if (!file)
        {
            std::cout << "FAT initial seek failed.\n";
            return false;
        }

        file.read(
            reinterpret_cast<char*>(&dummy),
            sizeof(dummy));

        if (!file)
        {
            std::cout << "FAT initial read failed.\n";
            return false;
        }



        file.clear();
        file.seekg(
            static_cast<std::streamoff>(
                volume.fatOffset + entryOffset),
            std::ios::beg);

        if (!file)
            return false;

        file.read(
            reinterpret_cast<char*>(bytes), 4);

        if (!file)
            return false;

        next =
            static_cast<uint32_t>(bytes[0]) |
            (static_cast<uint32_t>(bytes[1]) << 8) |
            (static_cast<uint32_t>(bytes[2]) << 16) |
            (static_cast<uint32_t>(bytes[3]) << 24);

        return true;
    }


    // ============================================================
    // STEP 8-2 / 8-3
    // 共通DiskReader・HexDumpの検証
    //
    // 既存のDUMP処理は変更しない。
    // 同じ物理位置を共通DiskReaderで読み取り、
    // 既存の結果と比較できるようにする。
    // ============================================================

    bool VerifyCommonDiskReader(
        uint64_t physicalOffset,
        const uint8_t* expectedData,
        size_t size,
        uint32_t bytesPerSector)
    {
        if (expectedData == nullptr || size == 0)
            return false;

        DiskReader reader;

        if (!reader.Open(
            DRIVE_PATH,
            bytesPerSector))
        {
            std::cout
                << "[COMMON] Drive open failed.\n";
            return false;
        }

        std::vector<uint8_t> buffer(size);

        if (!reader.Read(
            physicalOffset,
            buffer.data(),
            size))
        {
            std::cout
                << "[COMMON] Disk read failed.\n";
            return false;
        }

        bool matched =
            std::memcmp(
                buffer.data(),
                expectedData,
                size) == 0;

        std::cout
            << "[COMMON] Offset=0x"
            << std::hex << std::uppercase
            << physicalOffset
            << std::dec
            << " Size=" << size
            << " Compare="
            << (matched ? "MATCH" : "MISMATCH")
            << '\n';

        if (!matched)
        {
            std::cout
                << "[COMMON] Actual data:\n";

            HexDump::Print(
                buffer.data(),
                buffer.size(),
                physicalOffset);
        }

        return matched;
    }

    // ============================================================
    // STEP 7 : 指定範囲のファイルデータDUMP
    //
    // 修正内容
    // 1. セクター先頭位置から読み取る
    // 2. セクター内の必要なデータだけを取り出す
    // 3. クラスタ境界をまたぐ読み取りに対応
    // 4. NoFatChainによる読み取り方式の切り替え
    // 5. FATチェーンの異常・循環を検出
    //
    // 既存のファイル名検索処理には影響しない
    // ============================================================

    bool DumpFileRange(
        std::ifstream& file,
        const VolumeInfo& volume,
        const FileInfo& info,
        uint64_t fileOffset,
        uint64_t dumpSize)
    {
        // --------------------------------------------------------
        // 1. 基本パラメータの確認
        // --------------------------------------------------------

        if (volume.bytesPerSector == 0 ||
            volume.bytesPerCluster == 0 ||
            volume.bytesPerCluster % volume.bytesPerSector != 0)
        {
            std::cout << "Invalid sector or cluster size.\n";
            return false;
        }

        if (info.validDataLength > info.dataLength)
        {
            std::cout << "Invalid valid data length.\n";
            return false;
        }

        if (fileOffset >= info.dataLength)
        {
            std::cout << "Offset outside file.\n";
            return false;
        }

        uint64_t bytesToDump =
            std::min<uint64_t>(
                dumpSize,
                info.dataLength - fileOffset);

        bytesToDump =
            std::min<uint64_t>(
                bytesToDump,
                MAX_DUMP_BYTES);

        if (bytesToDump == 0)
        {
            std::cout << "Dump size is zero.\n";
            return false;
        }

        // --------------------------------------------------------
        // 2. ファイルに必要なクラスタ数を計算
        // --------------------------------------------------------

        uint64_t requiredClusters =
            info.dataLength / volume.bytesPerCluster +
            ((info.dataLength % volume.bytesPerCluster) != 0);

        if (requiredClusters == 0 ||
            requiredClusters > volume.maxClusterExclusive - 2)
        {
            std::cout << "Invalid file cluster count.\n";
            return false;
        }

        uint32_t cluster = info.firstCluster;

        if (cluster < 2 ||
            cluster >= volume.maxClusterExclusive)
        {
            std::cout << "Invalid file start cluster.\n";
            return false;
        }

        if (info.noFatChain &&
            requiredClusters >
            volume.maxClusterExclusive - cluster)
        {
            std::cout << "File exceeds cluster heap.\n";
            return false;
        }

        // --------------------------------------------------------
        // 3. 指定オフセットに対応するクラスタを求める
        // --------------------------------------------------------

        uint64_t skipClusters =
            fileOffset / volume.bytesPerCluster;

        uint64_t offsetInCluster =
            fileOffset % volume.bytesPerCluster;

        std::unordered_set<uint32_t> visited;
        visited.insert(cluster);

        if (info.noFatChain)
        {
            // 連続配置方式
            cluster += static_cast<uint32_t>(skipClusters);
        }
        else
        {
            // FATチェーン方式
            for (uint64_t i = 0; i < skipClusters; ++i)
            {
                uint32_t next = 0;

                if (!ReadNextCluster(
                    file, volume, cluster, next))
                {
                    std::cout << "FAT read failed.\n";
                    return false;
                }

                if (next < 2 ||
                    next >= volume.maxClusterExclusive ||
                    !visited.insert(next).second)
                {
                    std::cout << "Invalid FAT chain.\n";
                    return false;
                }

                cluster = next;
            }
        }

        // --------------------------------------------------------
        // 4. セクター単位の読み取りバッファを用意
        // --------------------------------------------------------

        std::vector<uint8_t> sectorBuffer(
            static_cast<size_t>(volume.bytesPerSector));

        uint64_t remaining = bytesToDump;
        uint64_t logicalOffset = fileOffset;

        // --------------------------------------------------------
        // 5. 指定範囲を読み取る
        // --------------------------------------------------------

        while (remaining > 0)
        {
            if (cluster < 2 ||
                cluster >= volume.maxClusterExclusive)
            {
                std::cout << "Invalid cluster.\n";
                return false;
            }

            // 現在のクラスタの物理開始位置
            uint64_t clusterOffset =
                volume.clusterHeapOffset +
                (static_cast<uint64_t>(cluster) - 2) *
                volume.bytesPerCluster;

            // 現在読み取りたい物理位置
            uint64_t physicalOffset =
                clusterOffset + offsetInCluster;

            // このクラスタから読み取るバイト数
            uint64_t clusterBytes =
                std::min<uint64_t>(
                    remaining,
                    volume.bytesPerCluster - offsetInCluster);

            if (physicalOffset >= volume.volumeBytes ||
                clusterBytes >
                volume.volumeBytes - physicalOffset)
            {
                std::cout << "Read outside volume.\n";
                return false;
            }

            std::cout
                << "\nCluster : " << cluster
                << " File Offset : " << logicalOffset
                << " Physical Offset : 0x"
                << std::hex << std::uppercase
                << physicalOffset
                << std::dec << '\n';

            // ----------------------------------------------------
            // 6. クラスタ内の必要な範囲をセクター単位で読む
            // ----------------------------------------------------

            uint64_t clusterRemaining = clusterBytes;
            uint64_t currentPhysicalOffset = physicalOffset;

            while (clusterRemaining > 0)
            {
                // セクター先頭位置へ切り下げる
                uint64_t sectorStart =
                    (currentPhysicalOffset /
                        volume.bytesPerSector) *
                    volume.bytesPerSector;

                // セクター内の相対位置
                uint64_t sectorOffset =
                    currentPhysicalOffset - sectorStart;

                // 今回のセクターから取得するバイト数
                uint64_t copyBytes =
                    std::min<uint64_t>(
                        clusterRemaining,
                        volume.bytesPerSector - sectorOffset);

                // ボリューム範囲を確認
                if (sectorStart >= volume.volumeBytes ||
                    volume.bytesPerSector >
                    volume.volumeBytes - sectorStart)
                {
                    std::cout << "Sector outside volume.\n";
                    return false;
                }

                // バッファを初期化
                std::fill(
                    sectorBuffer.begin(),
                    sectorBuffer.end(),
                    0);

                // ------------------------------------------------
                // 7. ValidDataLengthを考慮して読み取る
                // ------------------------------------------------

                uint64_t initializedBytes = 0;

                if (logicalOffset < info.validDataLength)
                {
                    initializedBytes =
                        std::min<uint64_t>(
                            copyBytes,
                            info.validDataLength - logicalOffset);
                }

                if (initializedBytes > 0)
                {
                    // セクター先頭へ移動
                    file.clear();

                    file.seekg(
                        static_cast<std::streamoff>(sectorStart),
                        std::ios::beg);

                    if (!file)
                    {
                        std::cout
                            << "Sector seek failed.\n";
                        return false;
                    }

                    // セクター全体を読み取る
                    file.read(
                        reinterpret_cast<char*>(
                            sectorBuffer.data()),
                        static_cast<std::streamsize>(
                            volume.bytesPerSector));

                    if (!file)
                    {
                        std::cout
                            << "Sector read failed.\n";
                        return false;
                    }

                    // ValidDataLengthを超える部分はゼロにする
                    if (initializedBytes < copyBytes)
                    {
                        std::fill(
                            sectorBuffer.begin() +
                            static_cast<size_t>(
                                sectorOffset + initializedBytes),
                            sectorBuffer.begin() +
                            static_cast<size_t>(
                                sectorOffset + copyBytes),
                            0);
                    }
                }

                // ------------------------------------------------
                // 8. 必要な部分だけHEX・ASCII表示する
                // ------------------------------------------------

                // ============================================================
                // STEP 8-3
                // 共通HexDumpクラスを使用してHEX・ASCII表示する
                // ============================================================

                HexDump::Print(
                    sectorBuffer.data() +
                    static_cast<size_t>(sectorOffset),
                    static_cast<size_t>(copyBytes),
                    currentPhysicalOffset);


                // ============================================================
                // STEP 8 : 共通DiskReaderの読み取り結果を検証
                // ============================================================

                if (initializedBytes == copyBytes)
                {
                    VerifyCommonDiskReader(
                        currentPhysicalOffset,
                        sectorBuffer.data() +
                        static_cast<size_t>(sectorOffset),
                        static_cast<size_t>(copyBytes),
                        static_cast<uint32_t>(
                            volume.bytesPerSector));
                }

                currentPhysicalOffset += copyBytes;
                logicalOffset += copyBytes;
                clusterRemaining -= copyBytes;
                remaining -= copyBytes;
            }

            // ----------------------------------------------------
            // 9. 次のクラスタへ進む
            // ----------------------------------------------------

            if (remaining == 0)
                break;

            offsetInCluster = 0;

            if (info.noFatChain)
            {
                // 連続配置方式
                ++cluster;
            }
            else
            {
                // FATチェーン方式
                uint32_t next = 0;

                if (!ReadNextCluster(
                    file, volume, cluster, next))
                {
                    std::cout << "FAT read failed.\n";
                    return false;
                }

                if (next < 2 ||
                    next >= volume.maxClusterExclusive ||
                    !visited.insert(next).second)
                {
                    std::cout << "Invalid FAT chain.\n";
                    return false;
                }

                cluster = next;
            }
        }

        return true;
    }
}

// ============================================================
// メニュー22：ファイル名指定DUMP
// ============================================================
void ShowExFatDumpFileByName()
{
    std::cout
        << "\n===== exFAT FILE DATA DUMP BY NAME =====\n";

    std::string targetPath;

    std::cout << "Input file path: ";
    std::getline(std::cin >> std::ws, targetPath);

    targetPath = NormalizePath(targetPath);

    if (targetPath.empty())
    {
        std::cout << "Empty file path.\n";
        return;
    }

    uint64_t fileOffset = 0;
    uint64_t dumpSize = 0;

    std::cout << "Input file offset: ";

    if (!(std::cin >> fileOffset))
    {
        std::cout << "Invalid offset.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::cout << "Input dump size (max 4096): ";

    if (!(std::cin >> dumpSize) || dumpSize == 0)
    {
        std::cout << "Invalid dump size.\n";
        std::cin.clear();
        std::cin.ignore(
            std::numeric_limits<std::streamsize>::max(), '\n');
        return;
    }

    std::ifstream file(
        DRIVE_PATH,
        std::ios::in | std::ios::binary);

    if (!file.is_open())
    {
        std::cout << "Drive open failed.\n";
        return;
    }

    VolumeInfo volume;

    if (!ReadVolumeInfo(file, volume))
    {
        std::cout << "Invalid exFAT volume.\n";
        return;
    }

    // Root DirectoryのFATチェーンを取得する
    uint32_t cluster = volume.rootCluster;
    uint64_t rootLength = 0;

    std::unordered_set<uint32_t> rootVisited;

    while (true)
    {
        if (cluster < 2 ||
            cluster >= volume.maxClusterExclusive ||
            !rootVisited.insert(cluster).second)
        {
            std::cout << "Invalid root directory chain.\n";
            return;
        }

        rootLength += volume.bytesPerCluster;

        uint32_t next = 0;

        if (!ReadNextCluster(file, volume, cluster, next))
        {
            std::cout << "Root FAT read failed.\n";
            return;
        }

        if (next >= 0xFFFFFFF8)
            break;

        if (next < 2 ||
            next >= volume.maxClusterExclusive)
        {
            std::cout << "Invalid root FAT entry.\n";
            return;
        }

        cluster = next;
    }

    FileInfo found;
    std::unordered_set<uint32_t> visited;

    if (!FindFileRecursive(
        volume.rootCluster,
        rootLength,
        false,
        "",
        targetPath,
        visited,
        found,
        0))
    {
        std::cout << "File not found.\n";
        return;
    }

    std::cout
        << "\nFile Name : " << found.path
        << "\nFirst Cluster : " << found.firstCluster
        << "\nData Length : " << found.dataLength
        << "\nValid Data Length : " << found.validDataLength
        << "\nNo FAT Chain : "
        << (found.noFatChain ? "Yes" : "No")
        << '\n';

    std::cout << "\n===== DUMP FILE DATA =====\n";

    if (DumpFileRange(
        file,
        volume,
        found,
        fileOffset,
        dumpSize))
    {
        std::cout
            << "\nFile data dump completed.\n";
    }
}