#include "DiskReaderTest.h"
#include "DiskReader.h"

#include <cstdint>
#include <iostream>
#include <limits>

// ============================================================
// テスト結果表示
// ============================================================

static void PrintTestResult(
    const char* testName,
    bool passed,
    const DiskReader& reader)
{
    std::cout
        << testName
        << " : "
        << (passed ? "PASS" : "FAIL")
        << '\n';

    std::cout
        << "  Error : "
        << reader.GetLastError()
        << '\n';
}

// ============================================================
// STEP 8-5 : 異常系テスト
// ============================================================

void RunDiskReaderErrorTests()
{
    std::cout
        << "\n===== DISK READER ERROR TEST =====\n";

    // --------------------------------------------------------
    // E1 : 不正なセクターサイズ
    // --------------------------------------------------------
    {
        DiskReader reader;

        bool result = reader.Open(
            R"(\\.\D:)",
            100);

        PrintTestResult(
            "E1 Invalid sector size",
            !result &&
            reader.GetLastError() ==
            "Invalid sector size.",
            reader);
    }

    // --------------------------------------------------------
    // E2 : 未オープン状態で読み取り
    // --------------------------------------------------------
    {
        DiskReader reader;

        uint8_t buffer[16]{};

        bool result = reader.Read(
            0,
            buffer,
            sizeof(buffer));

        PrintTestResult(
            "E2 Drive not open",
            !result &&
            reader.GetLastError() ==
            "Drive is not open.",
            reader);
    }

    // --------------------------------------------------------
    // E3 : nullptrを指定
    // --------------------------------------------------------
    {
        DiskReader reader;

        if (!reader.Open(
            R"(\\.\D:)",
            512))
        {
            std::cout
                << "E3 Setup failed: "
                << reader.GetLastError()
                << '\n';
        }
        else
        {
            bool result = reader.Read(
                0,
                nullptr,
                16);

            PrintTestResult(
                "E3 Null buffer",
                !result &&
                reader.GetLastError() ==
                "Null buffer.",
                reader);
        }
    }

    // --------------------------------------------------------
    // E4 : 読み取り範囲のオーバーフロー
    // --------------------------------------------------------
    {
        DiskReader reader;

        if (!reader.Open(
            R"(\\.\D:)",
            512))
        {
            std::cout
                << "E4 Setup failed: "
                << reader.GetLastError()
                << '\n';
        }
        else
        {
            uint8_t buffer[16]{};

            bool result = reader.Read(
                std::numeric_limits<uint64_t>::max() - 4,
                buffer,
                sizeof(buffer));

            PrintTestResult(
                "E4 Read range overflow",
                !result &&
                reader.GetLastError() ==
                "Read range overflow.",
                reader);
        }
    }

    std::cout
        << "\nDiskReader error tests completed.\n";
}