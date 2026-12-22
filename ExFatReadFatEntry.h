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

// ============================================================
// STEP 8-7 : exFAT FATエントリ共通読み取り
//
// FAT領域先頭の先行読み取りを維持する。
// FAT領域の範囲チェックを行う。
// ============================================================

bool ReadExFatFatEntryCommon(
    std::ifstream& file,
    uint64_t fatOffset,
    uint64_t fatLengthBytes,
    uint32_t cluster,
    uint32_t& value);