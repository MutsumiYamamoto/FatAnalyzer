#pragma once

// exFAT Root Directoryの開始アドレスを計算して表示する
void ShowExFatRootDirectoryOffset();

// exFAT Root DirectoryのRAWデータを表示する
void ShowExFatRootDirectoryRaw();

// Allocation Bitmap Entryを検索して表示する
void ShowExFatAllocationBitmapEntry();

// exFAT Allocation Bitmap本体を読み込んで表示する
void ShowExFatAllocationBitmapRaw();

// 指定クラスタのAllocation Bitmap使用状態を表示する
void ShowExFatClusterAllocation();

// exFAT Allocation Bitmapの使用・未使用クラスタ数を集計する
void ShowExFatAllocationSummary();

// exFAT Root DirectoryのFATクラスタチェーンを表示する
void ShowExFatRootDirectoryClusterChain();

// ============================================================
// STEP 6-2
// Root Directoryの複数クラスタ読み込み
// ============================================================

#include <vector>
#include <cstdint>

// Root DirectoryのFATチェーンをたどり、
// 全クラスタのデータをbufferへ格納する。
// 成功した場合true、失敗した場合falseを返す。
bool ReadExFatRootDirectoryClusters(
    std::vector<uint8_t>& buffer,
    std::vector<uint32_t>& clusterChain
);

// STEP 6-2の動作確認用
void ShowExFatRootDirectoryClusters();