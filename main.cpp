//#include <windows.h>
#include <fstream>
#include <iostream>
#include <limits>
#include <cstdint>
#include <string>

#include "FatDumpTools.h"
#include "FatReadBootSector.h"
#include "FatReadDirectory.h"
#include "FatReadMasterBootRecord.h"

#include "FileSystemDetector.h"
#include "ExFatReadBootSector.h"
#include "ExFatReadFatEntry.h"
#include "ExFatReadRootDirectory.h"
#include "ExFatDirectory.h"
#include "ExFatReadFileData.h"
#include "ExFatReadDirectoryClusters.h"
#include "ExFatSubDirectory.h"
#include "ExFatReadFileByName.h"

//#include "DiskReaderTest.h"

// ============================================================
// STEP 8-6 : メニュー選択入力の共通処理
//
// 数値以外の入力や入力範囲外を検出する。
// ============================================================

static bool ReadMenuChoice(int& choice)
{
	if (!(std::cin >> choice))
	{
		std::cout
			<< "Invalid menu input.\n";

		std::cin.clear();

		std::cin.ignore(
			std::numeric_limits<std::streamsize>::max(),
			'\n');

		return false;
	}

	return true;
}


// Main function to read the FAT32 boot sector and directory entries
int main()
{
	// コンソールの出力コードページをUTF-8に設定
//	SetConsoleOutputCP(CP_UTF8);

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

	// ============================================================
	// STEP 8-5 : DiskReader異常系テスト（一時的）
	// ============================================================
	//	RunDiskReaderErrorTests();

	// ===== 既存のメニュー =====

	while (true)
	{
		// ファイルシステムによってメニューを切り替える
		if (fsType == FileSystemType::FAT32)
		{
			// FAT32用メニュー
			std::cout
				<< "\n===== FAT32 Reader Menu =====\n"
				<< "1. SHOW MASTER BOOT RECORD\n"
				<< "2. Read Boot Sector\n"
				<< "3. Read Root Directory\n"
				<< "4. Read Root Directory with cluster chain\n"
				<< "5. DUMP FAT RAW\n"
				<< "6. DUMP FAT ENTRIES\n"
				<< "7. DUMP FILE DATA\n"
				<< "0. Exit\n"
				<< "Select an option: ";
		}
		else if (fsType == FileSystemType::exFAT)
		{
			// exFAT用メニュー
			std::cout
				<< "\n===== exFAT Reader Menu =====\n"
				<< "1. SHOW MASTER BOOT RECORD\n"
				<< "2. * Read Boot Sector\n"
				<< "3. SHOW ROOT DIRECTORY OFFSET\n"
				<< "4. Read Root Directory with cluster chain\n"
				<< "5. DUMP FAT RAW\n"
				<< "6. DUMP FAT ENTRIES\n"
				<< "7. DUMP FILE DATA\n"
				<< "8. SHOW ALLOCATION BITMAP (Not implemented)\n"
				<< "9. SHOW FAT CLUSTER CHAIN\n"
				<< "10. * DUMP ROOT DIRECTORY RAW(Root directory cluster raw data)\n"
				<< "11. SHOW ALLOCATION BITMAP ENTRY(entry:0x81)\n"
				<< "12. DUMP ALLOCATION BITMAP RAW\n"
				<< "13. SHOW CLUSTER ALLOCATION STATUS\n"
				<< "14. SHOW ALLOCATION SUMMARY\n"
				<< "15. ** SHOW FILE DIRECTORY ENTRIES(entry:0x85)\n"
				<< "16. ** SHOW STREAM EXTENSION ENTRIES(entry:0xC0)\n"
				<< "17. ** SHOW FILE NAME ENTRIES(entry:0xC1 and more)\n"
				<< "18. * READ ROOT DIRECTORY CLUSTERS\n" 
				<< "19. READ SUBDIRECTORY CLUSTERS\n"
				<< "20. ** SHOW SUBDIRECTORY ENTRIES\n" 
				<< "21. ** SHOW DIRECTORY TREE (RECURSIVE)\n"
				<< "22. DUMP FILE DATA BY NAME\n" 
				<< "0. Exit\n"
				<< "Select an option: ";
		}
		else
		{
			std::cout
				<< "\nUnsupported file system.\n";
			return 1;
		}

		// ============================================================
		// STEP 8-6 : メニュー選択入力
		// ============================================================

		int choice = -1;

		if (!ReadMenuChoice(choice))
		{
			// 入力エラーの場合はメニューを再表示する
			continue;
		}

		switch (choice) {
		case 0:
			return 0;

		case 1:
			ShowMasterBootRecord();	// MBR解析は共通機能
			break;

		case 2:
			if (fsType == FileSystemType::FAT32)
			{
				ReadBootSector();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ReadExFatBootSector();
			}
			break;

		case 3:
			if (fsType == FileSystemType::FAT32)
			{
				// 従来のFAT32 Root Directory表示
				ReadRootDirectory(false);
			}
			else if (fsType == FileSystemType::exFAT)
			{
				// exFAT Root Directory開始アドレス表示
				ShowExFatRootDirectoryOffset();
			}
			break;

		case 4:
			if (fsType == FileSystemType::FAT32)
			{
				// FAT32 Root Directoryのクラスタチェーン表示
				ReadRootDirectory(true);
			}
			else if (fsType == FileSystemType::exFAT)
			{
				// exFAT Root Directoryのクラスタチェーン表示
				ShowExFatRootDirectoryClusterChain();
			}
			break;


		case 5:
			if (fsType == FileSystemType::FAT32)
			{
				ShowDumpFatRaw();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ShowExFatDumpFatRaw();
			}
			break;

		case 6:
			if (fsType == FileSystemType::FAT32)
			{
				ShowDumpFatEntries();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				ShowExFatDumpFatEntries();
			}
			break;

		case 7:
			if (fsType == FileSystemType::FAT32)
			{
				// FAT32ファイル本体のダンプ
				ShowDumpFileData();
			}
			else if (fsType == FileSystemType::exFAT)
			{
				// exFATファイル本体のダンプ
				ShowExFatDumpFileData();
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

		case 9:
			if (fsType == FileSystemType::exFAT)
			{
				//exFat クラスタチェーンを表示
				ShowExFatClusterChain();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 10:
			if (fsType == FileSystemType::exFAT)
			{
				// exFAT Root DirectoryのRAWデータを表示
				ShowExFatRootDirectoryRaw();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 11:
			if (fsType == FileSystemType::exFAT)
			{
				// Allocation Bitmap Entryを自動検索する
				ShowExFatAllocationBitmapEntry();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 12:
			if (fsType == FileSystemType::exFAT)
			{
				// Allocation Bitmap本体を読み込んで表示
				ShowExFatAllocationBitmapRaw();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 13:
			if (fsType == FileSystemType::exFAT)
			{
				// 指定クラスタの使用状態を表示する
				ShowExFatClusterAllocation();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 14:
			if (fsType == FileSystemType::exFAT)
			{
				// Allocation Bitmap全体を集計する
				ShowExFatAllocationSummary();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 15:
			if (fsType == FileSystemType::exFAT)
			{
				// exFAT File Directory Entryを解析する
				ShowExFatFileDirectoryEntries();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 16:
			if (fsType == FileSystemType::exFAT)
			{
				// Stream Extension Entryを解析して表示する
				ShowExFatStreamExtensionEntries();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 17:
			if (fsType == FileSystemType::exFAT)
			{
				// exFAT File Name Entryを解析して表示する
				ShowExFatFileNameEntries();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 18:
			if (fsType == FileSystemType::exFAT)
			{
				// STEP 6-2
				// Root Directoryの複数クラスタ読み込み
				ShowExFatRootDirectoryClusters();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 19:
			if (fsType == FileSystemType::exFAT)
			{
				// STEP 7-1
				ShowExFatSubDirectoryClusters();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 20:
			if (fsType == FileSystemType::exFAT)
			{
				// STEP 7-2
				ShowExFatSubDirectoryEntries();
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

		case 21:
			if (fsType == FileSystemType::exFAT)
			{
				std::cout
					<< "\n===== exFAT DIRECTORY TREE =====\n";

				uint32_t startCluster = 0;
				uint64_t dataLength = 0;
				int noFatChainInput = 0;

				std::cout << "Input start cluster: ";
				if (!(std::cin >> startCluster))
				{
					std::cout << "Invalid input.\n";
					std::cin.clear();
					std::cin.ignore(
						std::numeric_limits<std::streamsize>::max(), '\n');
					break;
				}

				std::cout << "Input data length: ";
				if (!(std::cin >> dataLength))
				{
					std::cout << "Invalid input.\n";
					std::cin.clear();
					std::cin.ignore(
						std::numeric_limits<std::streamsize>::max(), '\n');
					break;
				}

				std::cout << "No FAT Chain? (1=Yes, 0=No): ";
				if (!(std::cin >> noFatChainInput) ||
					(noFatChainInput != 0 && noFatChainInput != 1))
				{
					std::cout << "Invalid input.\n";
					std::cin.clear();
					std::cin.ignore(
						std::numeric_limits<std::streamsize>::max(), '\n');
					break;
				}

				ParseExFatDirectoryRecursive(
					startCluster,
					dataLength,
					noFatChainInput == 1);
			}
			else
			{
				std::cout << "Invalid option.\n";
			}
			break;

			// ============================================================
			// STEP 7 : ファイル名指定によるexFATファイルDUMP
			// ============================================================

		case 22:
			if (fsType == FileSystemType::exFAT)
			{
				ShowExFatDumpFileByName();
			}
			else
			{
				std::cout << "Invalid option.\n";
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
