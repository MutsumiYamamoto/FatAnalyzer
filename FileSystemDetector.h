#pragma once
#pragma once

#include <cstdint>
#include <istream>

// ファイルシステムの種類
enum class FileSystemType
{
    Unknown,
    FAT32,
    exFAT
};

// ファイルシステム判定クラス
class FileSystemDetector
{
public:
    // Boot Sectorからファイルシステムを判定する
    static FileSystemType Detect(std::istream& file);

    // 判定結果を文字列に変換する
    static const char* ToString(FileSystemType type);
};