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