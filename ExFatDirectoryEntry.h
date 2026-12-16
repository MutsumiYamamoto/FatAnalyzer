#pragma once

#include <cstdint>

// ============================================================
// exFAT Directory Entry Type
// ============================================================

// File Directory Entry
constexpr uint8_t EXFAT_ENTRY_FILE = 0x85;

// Stream Extension Entry
constexpr uint8_t EXFAT_ENTRY_STREAM = 0xC0;

// File Name Entry
constexpr uint8_t EXFAT_ENTRY_FILENAME = 0xC1;

// ディレクトリエントリのサイズ
constexpr uint32_t EXFAT_DIRECTORY_ENTRY_SIZE = 32;


// ============================================================
// exFAT File Directory Entry
//
// EntryType = 0x85
//
// ファイル属性、日時、後続エントリ数などを管理する。
// ============================================================

#pragma pack(push, 1)

struct ExFatFileDirectoryEntry
{
    uint8_t entryType;              // 0x85
    uint8_t secondaryCount;         // 後続するSecondary Entryの数
    uint16_t setChecksum;           // エントリセットのチェックサム

    uint16_t fileAttributes;        // ファイル属性
    uint16_t reserved1;             // 予約領域

    uint32_t createTimestamp;       // 作成日時
    uint32_t lastModifiedTimestamp; // 最終更新日時
    uint32_t lastAccessedTimestamp; // 最終アクセス日時

    uint8_t create10msIncrement;    // 作成時刻の10ms単位補正
    uint8_t lastModified10msIncrement; // 更新時刻の10ms単位補正

    uint8_t createUtcOffset;        // 作成日時のUTCオフセット
    uint8_t lastModifiedUtcOffset;  // 更新日時のUTCオフセット
    uint8_t lastAccessedUtcOffset;  // アクセス日時のUTCオフセット

    uint8_t reserved2[7];           // 予約領域
};

static_assert(
    sizeof(ExFatFileDirectoryEntry) == 32,
    "ExFatFileDirectoryEntry must be 32 bytes"
    );


// ============================================================
// exFAT Stream Extension Entry
//
// EntryType = 0xC0
//
// ファイルサイズ、開始クラスタ、ファイル名の長さ、
// NoFatChainフラグなどを管理する。
// ============================================================

struct ExFatStreamExtensionEntry
{
    uint8_t entryType;              // 0xC0
    uint8_t generalSecondaryFlags;  // NoFatChainなどのフラグ
    uint8_t reserved1;              // 予約領域
    uint8_t nameLength;             // ファイル名のUTF-16コード単位数

    uint16_t nameHash;              // ファイル名のハッシュ値
    uint16_t reserved2;             // 予約領域

    uint64_t validDataLength;       // 有効データ長
    uint32_t reserved3;             // 予約領域

    uint32_t firstCluster;          // ファイルの開始クラスタ
    uint64_t dataLength;            // ファイルのデータ長
};

static_assert(
    sizeof(ExFatStreamExtensionEntry) == 32,
    "ExFatStreamExtensionEntry must be 32 bytes"
    );


// ============================================================
// exFAT File Name Entry
//
// EntryType = 0xC1
//
// UTF-16形式のファイル名を最大15コード単位格納する。
// 長いファイル名では複数のEntryを使用する。
// ============================================================

struct ExFatFileNameEntry
{
    uint8_t entryType;              // 0xC1
    uint8_t generalSecondaryFlags;  // Secondary Entryフラグ

    uint16_t fileName[15];          // UTF-16ファイル名
};

static_assert(
    sizeof(ExFatFileNameEntry) == 32,
    "ExFatFileNameEntry must be 32 bytes"
    );

#pragma pack(pop)


// ============================================================
// exFAT Stream Extension Flags
// ============================================================

// GeneralSecondaryFlagsのbit 1
// 1の場合、ファイルは連続クラスタに配置され、
// FATチェーンを使用しない。
constexpr uint8_t EXFAT_NO_FAT_CHAIN = 0x02;


// ============================================================
// exFAT File Attributes
// ============================================================

constexpr uint16_t EXFAT_ATTR_READ_ONLY = 0x0001;
constexpr uint16_t EXFAT_ATTR_HIDDEN = 0x0002;
constexpr uint16_t EXFAT_ATTR_SYSTEM = 0x0004;
constexpr uint16_t EXFAT_ATTR_DIRECTORY = 0x0010;
constexpr uint16_t EXFAT_ATTR_ARCHIVE = 0x0020;