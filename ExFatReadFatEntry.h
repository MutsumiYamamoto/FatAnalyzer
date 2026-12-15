#pragma once

#include <cstdint>
#include <fstream>

// 指定クラスタのFATエントリを取得
bool ReadExFatEntry(
    std::ifstream& file,
    uint64_t fatOffset,
    uint32_t cluster,
    uint32_t& value
);

// exFAT FAT RAW DUMP
void ShowExFatDumpFatRaw();

// exFAT FAT Entries表示
void ShowExFatDumpFatEntries();

// exFAT FATクラスタチェーン表示
void ShowExFatClusterChain();