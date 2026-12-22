#pragma once

#include <cstdint>
#include <cstddef>
#include <iosfwd>

// ============================================================
// STEP 8-3 : 共通HEX DUMPクラス
//
// FAT32 / exFAT 共通
//
// 16バイト単位でHEXとASCIIを表示する。
// ============================================================

class HexDump
{
public:

    // 標準出力へ表示
    static void Print(
        const uint8_t* buffer,
        size_t size,
        uint64_t offset);

    // 任意の出力ストリームへ表示
    static void Print(
        std::ostream& output,
        const uint8_t* buffer,
        size_t size,
        uint64_t offset);
};