#pragma once

#include <string>

// ============================================================
// STEP 8-7 : exFAT UTF-16 → UTF-8 共通変換
//
// UTF-16サロゲートペアに対応する。
// 不正なUTF-16の場合は空文字列を返す。
// ============================================================

std::string ExFatUtf16ToUtf8(
    const std::u16string& input);