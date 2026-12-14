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



// Read a FAT entry for a given cluster number
uint32_t ReadFatEntry(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t cluster)
{
#if 0
	std::cout
		<< "\n===== ReadFatEntry ====="
		<< "fatOffset="
		<< fatOffset
		<< " cluster="
		<< cluster
		<< std::endl;
#endif


	file.clear();
	file.seekg(fatOffset);
	file.peek();    //この処理がないとFATチェーンを途中から読めない

	uint64_t pos =
		fatOffset +
		static_cast<uint64_t>(cluster) * 4;

	// 目的位置を含むセクタの先頭
	uint64_t sectorStart =
		(pos / 512) * 512;

	// セクタ境界へ移動
	file.clear();
	file.seekg(sectorStart);
	file.peek();  //大容量ファイルを最後までクラスタチェーン出来ない件に対応

	// 目的位置へ移動
	file.clear();
	file.seekg(pos);

#if 0
	// seekg直後の状態を確認
	if (cluster >= 127 && cluster <= 131)
	{
		std::cout
			<< "[DEBUG SEEK] cluster=" << cluster
			<< " pos=" << pos
			<< " good=" << file.good()
			<< " fail=" << file.fail()
			<< " bad=" << file.bad()
			<< std::endl;
	}
#endif

	uint32_t value = 0;

	file.read(
		reinterpret_cast<char*>(&value),
		sizeof(value));
#if 0
	if (cluster >= 127 && cluster <= 131)
	{
		std::cout
			<< "[DEBUG FAT] cluster=" << cluster
			<< " pos=" << pos
			<< " value=0x" << std::hex << value
			<< std::dec
			<< " good=" << file.good()
			<< " fail=" << file.fail()
			<< " bad=" << file.bad()
			<< " eof=" << file.eof()
			<< std::endl;
	}
#endif
	return value & 0x0FFFFFFF;
}

// Convert a cluster number to a byte offset in the file
uint64_t ClusterToOffset(
	const FAT32BootSector& boot,
	uint32_t cluster)
{
	uint32_t firstDataSector =
		boot.reservedSectorCount +
		(boot.numFATs * boot.fatSize32);

	uint64_t sector =
		firstDataSector +
		((uint64_t)cluster - 2)
		* boot.sectorsPerCluster;

	return sector * boot.bytesPerSector;
}

// Check if a cluster number indicates the end of a cluster chain
bool IsEndOfChain(
	uint32_t cluster)
{
	return cluster >= 0x0FFFFFF8;
}



// Check if a directory entry represents a directory
bool IsDirectory(
	const DirectoryEntry& entry)
{
	return (entry.attr & 0x10) != 0;
}


// Print the cluster chain starting from a given cluster
void PrintClusterChain(
	std::ifstream& file,
	uint64_t fatOffset,
	uint32_t startCluster)
{
	//    std::cout
	//        << "\n===== PrintClusterChain ====="
	//        << fatOffset
	//        << std::endl;

	uint32_t cluster = startCluster;

	while (!IsEndOfChain(cluster))
	{
		std::cout << cluster;

		uint32_t next =
			ReadFatEntry(
				file,
				fatOffset,
				cluster);

		if (IsEndOfChain(next))

		{
			std::cout
				<< " -> EOF";
			break;
		}

		std::cout
			<< " -> ";

		cluster = next;
	}

	std::cout << std::endl;
}

// Read and print the contents of a directory starting from a given cluster
void ReadDirectory(
	std::ifstream& file,            // Reference to the input file stream
	const FAT32BootSector& boot,    // Reference to the FAT32 boot sector structure
	uint64_t fatOffset,             // Offset of the FAT in bytes
	uint32_t startCluster,          // Starting cluster number of the directory
	int depth,                  // Depth of the directory for indentation
	const DisplayOption& option)
{
	std::set<uint32_t> visitedClusters;

	uint32_t currentCluster =
		startCluster;

	while (!IsEndOfChain(
		currentCluster))    // Continue until the end of the cluster chain
	{
		if (visitedClusters.count(currentCluster))  // Check for loop detection
		{
			std::cout
				<< "Loop detected Cluster="
				<< currentCluster
				<< std::endl;
			break;
		}

		visitedClusters.insert(currentCluster); // Mark the current cluster as visited

		file.clear();
		file.seekg(fatOffset);
		file.peek();    //この処理がないとFATチェーンを途中から読めない

		uint64_t offset =
			ClusterToOffset(
				boot,
				currentCluster);    // Calculate the byte offset of the current cluster

		file.clear();
		file.seekg(offset); // Move the file read position to the calculated offset

		if (!file)
		{
			return;
		}

		size_t bytesPerCluster =
			boot.bytesPerSector *
			boot.sectorsPerCluster; // Calculate the number of bytes in a cluster

		size_t entryCount =
			bytesPerCluster /
			sizeof(DirectoryEntry); // Calculate the number of directory entries in the cluster

		std::vector<uint32_t> subDirectories;

		for (size_t i = 0;
			i < entryCount;
			i++)    // Loop through each directory entry in the cluster
		{
			DirectoryEntry entry{};

			file.read(
				reinterpret_cast<char*>(&entry),
				sizeof(entry));

			if (!file)
			{
				return;
			}

			// 未使用
			if ((uint8_t)entry.name[0] == 0x00)
			{
				break;
			}

			// 削除済み
			if ((uint8_t)entry.name[0] == 0xE5)
			{
				continue;
			}

			// LFN
			if (entry.attr == 0x0F)
			{
				continue;
			}

			std::string filename =
				CreateShortName(entry); // Create a short name from the directory entry

			uint32_t cluster =
				GetClusterNumber(entry);    // Get the cluster number from the directory entry

			//
			// インデント表示
			//
			for (int d = 0; d < depth; d++)
			{
				std::cout << "  ";
			}

			PrintDirectoryEntry(entry); // Print information about the directory entry

			if (option.showClusterChain &&
				!IsDirectory(entry) &&
				cluster != 0)
			{
				// 現在位置を保存
				std::streampos currentPos =
					file.tellg();

				for (int d = 0; d < depth + 1; d++)
				{
					std::cout << " ";
				}

				std::cout
					<< "Chain : ";

				//クラスタチェーンを表示
				PrintClusterChain(
					file,
					fatOffset,
					cluster);

				// 読み取り位置を元に戻す
				file.clear();

				// セクタ境界に移動してから読み取り位置を復元
				uint64_t pos =
					static_cast<uint64_t>(currentPos);
				uint64_t sectorStart =
					(pos / boot.bytesPerSector)
					* boot.bytesPerSector;
				file.seekg(sectorStart);  //ファイル発見時のクラスタチェーン表示後、そのディレクトリの探索をやめてしまう件に対応
				file.peek();

				file.clear();
				file.seekg(currentPos);

#if 0
				// 復元状態の確認
				std::cout
					<< "[DEBUG] currentPos="
					<< currentPos
					<< " rdstate="
					<< file.rdstate()
					<< " bad="
					<< file.bad()
					<< " fail="
					<< file.fail()
					<< " eof="
					<< file.eof()
					<< std::endl;
#endif

			}

			//
			// サブディレクトリを再帰探索
			//
			if (IsDirectory(entry))
			{
				// "." と ".." は除外
				if (filename == "." ||
					filename == "..")
				{
					continue;
				}

				// Volume Label除外
				if (cluster == 0)
				{
					continue;
				}

				subDirectories.push_back(
					cluster);

			}

		}

		for (auto dirCluster : subDirectories)  // Loop through each subdirectory cluster and recursively read its contents
		{
			std::cout
				<< std::string(depth * 2, ' ')
				<< "[ENTER] Cluster "
				<< dirCluster
				<< std::endl;

			ReadDirectory(
				file,
				boot,
				fatOffset,
				dirCluster,
				depth + 1,
				option);
		}

		currentCluster =
			ReadFatEntry(
				file,
				fatOffset,
				currentCluster);
	}
}


int ReadRootDirectory(bool showClusterChain)
{
	std::cout
		<< "\n===== SHOW ROOT DIRECTORY ====="
		//       << fatOffset
		<< std::endl;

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

	DisplayOption option;
	option.showClusterChain = showClusterChain;

	ReadDirectory(
		file,
		boot,
		fatOffset,
		boot.rootCluster,  // Read and print the root directory entries starting from the root cluster
		0,  // Depth for indentation
		option);

#ifdef TEST_DUMP
	uint64_t pos =
		ClusterToOffset(boot, 6);

	file.clear();
	file.seekg(pos);

	unsigned char buf[16];

	file.read(
		reinterpret_cast<char*>(buf),
		sizeof(buf));

	for (int i = 0; i < 16; i++)
	{
		printf("%02X ", buf[i]);
	}
	printf("\n");
#endif

	return 0;

}

