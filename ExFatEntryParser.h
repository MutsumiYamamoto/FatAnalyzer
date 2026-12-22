#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

// ============================================================
// STEP 8-7 : exFATディレクトリエントリ共通パーサー
//
// File Directory Entry（0x85）
// Stream Extension Entry（0xC0）
// File Name Entry（0xC1）
//
// これらを1つのファイル情報として解析する。
// ============================================================

struct ExFatParsedEntry
{
    std::string name;

    uint32_t firstCluster = 0;

    uint64_t dataLength = 0;
    uint64_t validDataLength = 0;

    uint16_t fileAttributes = 0;

    bool isDirectory = false;
    bool noFatChain = false;

    size_t bufferOffset = 0;
};

// ディレクトリバッファからファイル情報一覧を取得する
bool ParseExFatEntrySets(
    const std::vector<uint8_t>& directoryBuffer,
    std::vector<ExFatParsedEntry>& entries);