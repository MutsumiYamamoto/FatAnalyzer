#include "DiskReader.h"

#include <algorithm>
#include <cstring>
#include <limits>

// ============================================================
// デストラクタ
// ============================================================

DiskReader::~DiskReader()
{
    Close();
}

// ============================================================
// ドライブを開く
// ============================================================

bool DiskReader::Open(
    const std::string& drivePath,
    uint32_t bytesPerSector)
{
    Close();

    lastError_.clear();

    if (bytesPerSector < 512 ||
        bytesPerSector > 4096 ||
        (bytesPerSector &
            (bytesPerSector - 1)) != 0)
    {
        lastError_ = "Invalid sector size.";
        return false;
    }

    bytesPerSector_ = bytesPerSector;

    file_.open(
        drivePath,
        std::ios::in | std::ios::binary);

    if (!file_.is_open())
    {
        lastError_ = "Drive open failed.";
        return false;
    }

    return true;
}

// ============================================================
// ドライブを閉じる
// ============================================================

void DiskReader::Close()
{
    if (file_.is_open())
    {
        file_.close();
    }

    file_.clear();
}

// ============================================================
// ドライブ状態
// ============================================================

bool DiskReader::IsOpen() const
{
    return file_.is_open();
}

// ============================================================
// セクターサイズ取得
// ============================================================

uint32_t DiskReader::GetBytesPerSector() const
{
    return bytesPerSector_;
}

// ============================================================
// 指定セクターを読み取る
// ============================================================

bool DiskReader::ReadSector(
    uint64_t sectorNumber,
    std::vector<uint8_t>& buffer)
{
    lastError_.clear();

    if (!IsOpen())
    {
        lastError_ = "Drive is not open.";
        return false;
    }

    if (sectorNumber >
        std::numeric_limits<uint64_t>::max()
        / bytesPerSector_)
    {
        lastError_ = "Sector offset overflow.";
        return false;
    }

    uint64_t offset =
        sectorNumber * bytesPerSector_;

    buffer.resize(bytesPerSector_);

    file_.clear();

    file_.seekg(
        static_cast<std::streamoff>(offset),
        std::ios::beg);

    if (!file_)
    {
        lastError_ = "Sector seek failed.";
        return false;
    }

    file_.read(
        reinterpret_cast<char*>(buffer.data()),
        static_cast<std::streamsize>(
            bytesPerSector_));

    if (!file_)
    {
        lastError_ = "Sector read failed.";
        return false;
    }

    return true;
}
// ============================================================
// 任意のバイト位置から読み取る
//
// 例：
// offset = 0x77FF0
// size   = 64
//
// セクター先頭から読み取り、
// 必要な部分だけをコピーする。
// ============================================================
bool DiskReader::Read(
    uint64_t offset,
    void* buffer,
    size_t size)
{
    lastError_.clear();

    if (!IsOpen())
    {
        lastError_ = "Drive is not open.";
        return false;
    }

    if (size == 0)
        return true;

    if (buffer == nullptr)
    {
        lastError_ = "Null buffer.";
        return false;
    }

    if (size >
        std::numeric_limits<uint64_t>::max() - offset)
    {
        lastError_ = "Read range overflow.";
        return false;
    }


    uint8_t* destination =
        static_cast<uint8_t*>(buffer);

    uint64_t currentOffset = offset;

    size_t remaining = size;

    std::vector<uint8_t> sectorBuffer;

    while (remaining > 0)
    {
        // 対象セクター番号
        uint64_t sectorNumber =
            currentOffset / bytesPerSector_;

        // セクター内オフセット
        size_t offsetInSector =
            static_cast<size_t>(
                currentOffset % bytesPerSector_);

        // セクターを読み取る
        if (!ReadSector(
            sectorNumber,
            sectorBuffer))
        {
            return false;
        }

        // 今回コピーするバイト数
        size_t copySize =
            std::min(
                remaining,
                static_cast<size_t>(
                    bytesPerSector_ - offsetInSector));

        std::memcpy(
            destination,
            sectorBuffer.data() + offsetInSector,
            copySize);

        destination += copySize;
        currentOffset += copySize;
        remaining -= copySize;
    }

    return true;
}

// ============================================================
// 最後に発生したエラー内容を取得する
// ============================================================

const std::string& DiskReader::GetLastError() const
{
    return lastError_;
}