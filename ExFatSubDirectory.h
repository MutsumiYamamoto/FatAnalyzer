#pragma once

#include "ExFatReadDirectoryClusters.h"

// ============================================================
// STEP 7-2
// サブディレクトリのエントリ解析
// ============================================================

void ParseExFatDirectoryEntries(
    const ExFatDirectoryData& directory
);

// メニュー20
void ShowExFatSubDirectoryEntries();