#include "HexDump.h"

#include <algorithm>
#include <iomanip>
#include <iostream>

// ============================================================
// 標準出力へHEX DUMP
// ============================================================

void HexDump::Print(
    const uint8_t* buffer,
    size_t size,
    uint64_t offset)
{
    Print(
        std::cout,
        buffer,
        size,
        offset);
}

// ============================================================
// 指定ストリームへHEX DUMP
// ============================================================

void HexDump::Print(
    std::ostream& output,
    const uint8_t* buffer,
    size_t size,
    uint64_t offset)
{
    if (buffer == nullptr || size == 0)
        return;

    constexpr size_t BYTES_PER_LINE = 16;

    // 呼び出し元の表示状態を保存する
    std::ios oldState(nullptr);
    oldState.copyfmt(output);

    for (size_t pos = 0;
        pos < size;
        pos += BYTES_PER_LINE)
    {
        size_t count =
            std::min(
                BYTES_PER_LINE,
                size - pos);

        // オフセット表示
        output
            << std::hex
            << std::uppercase
            << std::setw(8)
            << std::setfill('0')
            << offset + pos
            << " : ";

        // HEX表示
        for (size_t i = 0;
            i < BYTES_PER_LINE;
            ++i)
        {
            if (i < count)
            {
                output
                    << std::setw(2)
                    << static_cast<unsigned>(
                        buffer[pos + i])
                    << ' ';
            }
            else
            {
                output << "   ";
            }
        }

        output << "|";

        // ASCII表示
        for (size_t i = 0;
            i < count;
            ++i)
        {
            uint8_t c = buffer[pos + i];

            if (c >= 0x20 && c <= 0x7E)
            {
                output
                    << static_cast<char>(c);
            }
            else
            {
                output << '.';
            }
        }

        output << "|\n";
    }

    // 呼び出し元の表示状態を復元する
    output.copyfmt(oldState);
}