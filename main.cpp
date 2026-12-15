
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

#include "FileSystemDetector.h"
#include "ExFatReadBootSector.h"
#include "ExFatReadFatEntry.h"


// Main function to read the FAT32 boot sector and directory entries
int main()
{
	// ===== ファイルシステム判定 =====

	std::ifstream file(
		R"(\\.\D:)",
		std::ios::binary
	);

	if (!file.is_open())
	{
		std::cout
			<< "Drive open failed."
			<< std::endl;

		return 1;
	}

	FileSystemType fsType =
		FileSystemDetector::Detect(file);

	std::cout
		<< "\n===== FILE SYSTEM DETECTION =====\n"
		<< "File System : "
		<< FileSystemDetector::ToString(fsType)
		<< std::endl;

	file.close();

	// ===== 既存のメニュー =====

	while (true)
	{
		// ファイルシステムによってメニューを切り替える
		if (fsType == FileSystemType::FAT32)
		{
			// FAT32用メニュー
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
		}
		else if (fsType == FileSystemType::exFAT)
		{
			// exFAT用メニュー
			std::cout
				<< "\n===== exFAT Reader Menu =====\n"
				<< "1. Read Boot Sector\n"
				<< "2. Read Root Directory (Not implemented)\n"
				<< "3. Read Root Directory with cluster chain (Not implemented)\n"
				<< "4. DUMP FAT RAW\n"
				<< "5. DUMP FAT ENTRIES\n"
				<< "6. SHOW MASTER BOOT RECORD\n"
				<< "7. DUMP FILE DATA (Not implemented)\n"
				<< "8. SHOW ALLOCATION BITMAP (Not implemented)\n"
				<< "9. SHOW FAT CLUSTER CHAIN\n"
				<< "0. Exit\n"
				<< "Select an option: ";
		}
		else
		{
			std::cout
				<< "\nUnsupported file system.\n";
			return 1;
		}

		int choice;
		std::cin >> choice;

		// 以下にswitch(choice)を配置
		switch (choice)
		{
		case 0:
			return 0;

		case 6:
			ShowMasterBootRecord();	// MBR解析は共通機能
			break;

		case 1:
			if (fsType == FileSystemType::FAT32)
			{
				ReadBootSector();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ReadExFatBootSector();
			}
			break;

		case 4:
			if (fsType == FileSystemType::FAT32)
			{
				ShowDumpFatRaw();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ShowExFatDumpFatRaw();
			}
			break;

		case 5:
			if (fsType == FileSystemType::FAT32)
			{
				ShowDumpFatEntries();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ShowExFatDumpFatEntries();
			}
			break;

		case 9:
			if (fsType == FileSystemType::exFAT)
			{
				ShowExFatClusterChain();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 2:
		case 3:
		case 7:


			if (fsType == FileSystemType::FAT32)
			{
				//FAT32解析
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
				case 7:
					ShowDumpFileData();
					break;

				default:
					std::cout << "Invalid option. Please try again." << std::endl;
					break;
				}
			}
			else {
				std::cout
					<< "exFAT function is not implemented yet."
					<< std::endl;
			}
			break;

		case 8:
			if (fsType == FileSystemType::exFAT)
			{
				std::cout
					<< "Allocation Bitmap function is not implemented yet."
					<< std::endl;
			}
			else
			{
				std::cout << "Invalid option." << std::endl;
			}
			break;

		default:
			std::cout
				<< "Invalid option. Please try again."
				<< std::endl;
			break;
		}

	}


	return 0;
}
