#if 0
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
#include "FatReadDirectoryEntry.h"
#include "FatReadDirectory.h"
#include "FatDumpTools.h"
#include "FatReadFatEntry.h"




// Main function to read the FAT32 boot sector and directory entries
int main()
{


	while (true) {
		std::cout
			<< "\n===== FAT32 Reader Menu =====\n"
			<< "1. Read Boot Sector\n"
			<< "2. Read Root Directory\n"
			<< "3. Read Root Directory with cluster chain\n"
			<< "4. DUMP FAT RAW\n"
			<< "5. DUMP FAT ENTRIES\n"
			<< "6. SHOW MASTER BOOT RECORD\n"
			<< "7. DUMP FILE DATA\n"
			<< "0. Exit\n"
			<< "Select an option: ";
		int choice;
		std::cin >> choice;
		switch (choice)
		{
		case 1:
			ReadBootSector();
			break;
		case 2:
			ReadRootDirectory(false);
			break;
		case 3:
			ReadRootDirectory(true);
			break;        
		case 4:
			ShowDumpFatRaw();
			break;        
		case 5:
			ShowDumpFatEntries();
			break;
		case 6:
			ShowMasterBootRecord();
			break;
		case 7:
			ShowDumpFileData();
			break;
		case 0:
			return 0;
		default:
			std::cout << "Invalid option. Please try again." << std::endl;
			break;
		}

	}


#if 0
	std::cout
		<< "\n===== DATA DIRECTORY =====\n";

	ReadDirectory(
		file,
		boot,
		fatOffset,
		189);

	std::cout
		<< "\n===== PrintClusterChain =====\n";
	PrintClusterChain(
		file,
		fatOffset,
		6);

	std::cout << "\n===== FAT DUMP =====" << std::endl;

	for (uint32_t c = 180; c <= 210; c++)
	{
		uint32_t next =
			ReadFatEntry(
				file,
				fatOffset,
				c);

		std::cout
			<< "FAT[" << c << "]="
			<< next
			<< std::endl;
	}

	DumpFatRaw(
		file,
		fatOffset,
		32); // Dump the first 32 bytes of the FAT

	DumpFatEntries(file, fatOffset, 0, 20); // Dump FAT entries from cluster 0 to 20
	DumpFatEntries(file, fatOffset, 180, 200);

#endif



	return 0;
}
#endif
