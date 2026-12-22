#pragma once

#include <cstdint>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

// ============================================================
// STEP 8-2 : 共通ディスク読み取りクラス
//
// FAT32 / exFAT 共通
//
// 物理ボリュームを読み取り専用で開く。
// 任意のバイト位置からの読み取りに対応する。
//
// 実際のディスクアクセスはセクター単位で行う。
// ============================================================

class DiskReader
{
public:

    DiskReader() = default;

    ~DiskReader();

    // コピーは禁止する
    DiskReader(const DiskReader&) = delete;
    DiskReader& operator=(const DiskReader&) = delete;

    // ドライブを開く
    bool Open(
        const std::string& drivePath,
        uint32_t bytesPerSector = 512);

    // ドライブを閉じる
    void Close();

    // 開いているか確認
    bool IsOpen() const;

    // 任意のバイト位置から読み取る
    bool Read(
        uint64_t offset,
        void* buffer,
        size_t size);

    // 指定セクターを読み取る
    bool ReadSector(
        uint64_t sectorNumber,
        std::vector<uint8_t>& buffer);

    // セクターサイズを取得
    uint32_t GetBytesPerSector() const;

    // 最後に発生したエラー内容を取得する
    const std::string& GetLastError() const;

private:

    std::ifstream file_;

    uint32_t bytesPerSector_ = 512;

    // 最後に発生したエラー内容
    std::string lastError_;
};