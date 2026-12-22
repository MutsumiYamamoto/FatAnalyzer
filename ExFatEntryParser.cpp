#include "ExFatEntryParser.h"

#include "ExFatDirectoryEntry.h"
#include "ExFatString.h"

#include <cstring>

// ============================================================
// exFATディレクトリエントリセット共通解析
//
// 0x85 + 0xC0 + 0xC1... を1セットとして解析する。
//
// 不正なエントリセットを検出した場合はfalseを返す。
// ============================================================

bool ParseExFatEntrySets(
    const std::vector<uint8_t>& directoryBuffer,
    std::vector<ExFatParsedEntry>& entries)
{
    constexpr size_t ENTRY_SIZE = 32;

    entries.clear();

    for (size_t offset = 0;
        offset + ENTRY_SIZE <= directoryBuffer.size();)
    {
        uint8_t entryType =
            directoryBuffer[offset];

        // ディレクトリエントリ終端
        if (entryType == 0x00)
        {
            break;
        }

        // File Directory Entry以外はスキップ
        if (entryType != EXFAT_ENTRY_FILE)
        {
            offset += ENTRY_SIZE;
            continue;
        }

        // ----------------------------------------------------
        // 1. File Directory Entryを取得
        // ----------------------------------------------------

        ExFatFileDirectoryEntry fileEntry{};

        std::memcpy(
            &fileEntry,
            directoryBuffer.data() + offset,
            sizeof(fileEntry));

        size_t secondaryCount =
            fileEntry.secondaryCount;

        size_t remainingEntries =
            (directoryBuffer.size() - offset) / ENTRY_SIZE;

        if (secondaryCount < 2 ||
            secondaryCount >= remainingEntries)
        {
            return false;
        }

        size_t nextOffset =
            offset + (secondaryCount + 1) * ENTRY_SIZE;

        // ----------------------------------------------------
        // 2. Stream Extension Entryを取得
        // ----------------------------------------------------

        size_t streamOffset =
            offset + ENTRY_SIZE;

        if (directoryBuffer[streamOffset] !=
            EXFAT_ENTRY_STREAM)
        {
            return false;
        }

        ExFatStreamExtensionEntry streamEntry{};

        std::memcpy(
            &streamEntry,
            directoryBuffer.data() + streamOffset,
            sizeof(streamEntry));

        // ----------------------------------------------------
        // 3. File Name Entryを連結
        // ----------------------------------------------------

        std::u16string utf16Name;

        for (size_t i = 2;
            i <= secondaryCount;
            ++i)
        {
            size_t nameOffset =
                offset + i * ENTRY_SIZE;

            if (directoryBuffer[nameOffset] !=
                EXFAT_ENTRY_FILENAME)
            {
                continue;
            }

            ExFatFileNameEntry nameEntry{};

            std::memcpy(
                &nameEntry,
                directoryBuffer.data() + nameOffset,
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

        if (utf16Name.size() !=
            streamEntry.nameLength)
        {
            return false;
        }

        // ----------------------------------------------------
        // 4. UTF-16 → UTF-8変換
        // ----------------------------------------------------

        std::string name =
            ExFatUtf16ToUtf8(utf16Name);

        if (name.empty() &&
            !utf16Name.empty())
        {
            return false;
        }

        // ----------------------------------------------------
        // 5. 解析結果を格納
        // ----------------------------------------------------

        ExFatParsedEntry parsed{};

        parsed.name = name;

        parsed.firstCluster =
            streamEntry.firstCluster;

        parsed.dataLength =
            streamEntry.dataLength;

        parsed.validDataLength =
            streamEntry.validDataLength;

        parsed.fileAttributes =
            fileEntry.fileAttributes;

        parsed.isDirectory =
            (fileEntry.fileAttributes &
                EXFAT_ATTR_DIRECTORY) != 0;

        parsed.noFatChain =
            (streamEntry.generalSecondaryFlags &
                EXFAT_NO_FAT_CHAIN) != 0;

        parsed.bufferOffset = offset;

        entries.push_back(parsed);

        // 次のエントリセットへ進む
        offset = nextOffset;
    }

    return true;
}