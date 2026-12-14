

#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

#include <cerrno>
#include <cstring>

#include "FatBootReader.h"
#include "FatReadBootSector.h"
#include "FatReadMasterBootRecord.h"
#include "FatReadDirectory.h"
#include "FatDumpTools.h"
#include "FatReadFatEntry.h"



void DumpFatRaw(
	std::ifstream& file,
	uint64_t fatOffset,
	size_t bytesToDump)
{
	std::cout
		<< "\n===== DUMP FAT RAW ====="
		//       << fatOffset
		<< std::endl;

	file.clear();
	file.seekg(fatOffset);
	for (size_t i = 0; i < bytesToDump; ++i)
	{
		unsigned char c = 0;
		file.read(
			reinterpret_cast<char*>(&c),
			1);
		printf("%02X ", c);
		if ((i + 1) % 16 == 0)
		{
			printf("\n");
		}
	}


}




int ShowDumpFatRaw()
{
	const char* drive = R"(\\.\D:)";

	std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

	if (!file)
	{
		std::cout << "Drive open failed." << std::endl;
		return 1;
	}

	FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

	file.read(
		reinterpret_cast<char*>(&boot),
		sizeof(boot));  // Read the boot sector into the structure

	if (!file)
	{
		std::cout << "Read failed." << std::endl;
		return 1;
	}

	uint64_t fatOffset =
		static_cast<uint64_t>(
			boot.reservedSectorCount)
		* boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

	int bytes;
	std::cout << "input display byte nums: " << std::endl;
	std::cin >> bytes;

	DumpFatRaw(
		file,
		fatOffset,
		bytes); // Dump the first 32 bytes of the FAT

	return 0;
}



// Dump FAT entries from start to end cluster numbers
void DumpFatEntries(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t start,
	uint32_t end)
{

	std::cout
		<< "\n===== Dump FAT entries ====="
		//       << fatOffset
		<< std::endl;

	for (uint32_t c = start; c <= end; ++c)
	{
		uint32_t value =
			ReadFatEntry(
				file,
				fatOffset,
				c);

		std::cout
			<< "FAT[" << c << "] = 0x"
			<< std::hex
			<< value
			<< std::dec
			<< std::endl;
	}
}


int ShowDumpFatEntries()
{
	const char* drive = R"(\\.\D:)";

	std::ifstream file(drive, std::ios::binary);    // Open the drive in binary mode

	if (!file)
	{
		std::cout << "Drive open failed." << std::endl;
		return 1;
	}

	FAT32BootSector boot{}; // Create a FAT32BootSector structure to hold the boot sector data

	file.read(
		reinterpret_cast<char*>(&boot),
		sizeof(boot));  // Read the boot sector into the structure

	if (!file)
	{
		std::cout << "Read failed." << std::endl;
		return 1;
	}

	uint64_t fatOffset =
		static_cast<uint64_t>(
			boot.reservedSectorCount)
		* boot.bytesPerSector;  // Calculate the offset of the FAT in bytes

	int startCluster;
	int endCluster;
	std::cout << "input start cluster: " << std::endl;
	std::cin >> startCluster;
	std::cout << "input end cluster: " << std::endl;
	std::cin >> endCluster;
	DumpFatEntries(file, fatOffset, startCluster, endCluster); // Dump FAT entries from cluster 0 to 20

	return 0;
}




