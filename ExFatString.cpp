#include "ExFatString.h"

#include <cstdint>

// ============================================================
// UnicodeコードポイントをUTF-8へ変換して追加する
// ============================================================

static void AppendUtf8(
    std::string& output,
    uint32_t codePoint)
{
    if (codePoint <= 0x7F)
    {
        output.push_back(
            static_cast<char>(codePoint));
    }
    else if (codePoint <= 0x7FF)
    {
        output.push_back(
            static_cast<char>(
                0xC0 | (codePoint >> 6)));

        output.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)));
    }
    else if (codePoint <= 0xFFFF)
    {
        output.push_back(
            static_cast<char>(
                0xE0 | (codePoint >> 12)));

        output.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)));

        output.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)));
    }
    else
    {
        output.push_back(
            static_cast<char>(
                0xF0 | (codePoint >> 18)));

        output.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 12) & 0x3F)));

        output.push_back(
            static_cast<char>(
                0x80 | ((codePoint >> 6) & 0x3F)));

        output.push_back(
            static_cast<char>(
                0x80 | (codePoint & 0x3F)));
    }
}

// ============================================================
// UTF-16 → UTF-8 共通変換
// ============================================================

std::string ExFatUtf16ToUtf8(
    const std::u16string& input)
{
    std::string output;

    for (size_t i = 0; i < input.size(); ++i)
    {
        uint32_t codePoint = input[i];

        // 上位サロゲート
        if (codePoint >= 0xD800 &&
            codePoint <= 0xDBFF)
        {
            if (i + 1 >= input.size())
                return "";

            uint32_t low = input[++i];

            if (low < 0xDC00 ||
                low > 0xDFFF)
            {
                return "";
            }

            codePoint =
                0x10000 +
                ((codePoint - 0xD800) << 10) +
                (low - 0xDC00);
        }
        // 単独の下位サロゲート
        else if (codePoint >= 0xDC00 &&
            codePoint <= 0xDFFF)
        {
            return "";
        }

        AppendUtf8(output, codePoint);
    }

    return output;
}