#pragma once

#include <cstdint>
#include <vector>

// ============================================================
// STEP 7-1
// exFATディレクトリ読み込み結果
// ============================================================

struct ExFatDirectoryData
{
    // ディレクトリ本体のデータ
    std::vector<uint8_t> buffer;

    // 読み込んだクラスタ番号
    std::vector<uint32_t> clusterChain;

    // 1クラスタのバイト数
    uint64_t bytesPerCluster = 0;

    // Cluster Heapの開始バイト位置
    uint64_t clusterHeapOffset = 0;

    // ディレクトリのデータ長
    uint64_t dataLength = 0;
};

// 指定ディレクトリのクラスタを読み込む
bool ReadExFatDirectoryClusters(
    uint32_t startCluster,
    uint64_t dataLength,
    bool noFatChain,
    ExFatDirectoryData& result
);

// メニュー19
void ShowExFatSubDirectoryClusters();