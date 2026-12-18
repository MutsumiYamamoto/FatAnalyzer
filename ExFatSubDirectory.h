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

// STEP 5 : exFATサブディレクトリ再帰解析
void ParseExFatDirectoryRecursive(
    uint32_t startCluster,
    uint64_t dataLength,
    bool noFatChain);