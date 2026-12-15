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
		(pos / 512) * 512;		// 512:boot.bytesPerSector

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
