#pragma once

#include <cstdint>

// ============================================================
// MBR Partition Entry
// ============================================================

struct MBRPartitionEntry
{
    uint8_t bootFlag;
    uint8_t partitionType;
    uint32_t startLBA;
    uint32_t sectorCount;
};


// ============================================================
// Read 32-bit Little Endian Value
// ============================================================

uint32_t ReadLE32(const uint8_t* data);


// ============================================================
// Get Partition Type Name
// ============================================================

const char* GetPartitionTypeName(uint8_t type);

// ============================================================
// Parse MBR Partition Entry
// ============================================================

MBRPartitionEntry ParseMBRPartition(
    const uint8_t* data);


// ============================================================
// Print MBR Partition Entry
// ============================================================

void PrintMBRPartition(
    const MBRPartitionEntry& entry,
    int partitionNumber);


// ============================================================
// Show Master Boot Record
// ============================================================

int ShowMasterBootRecord();
