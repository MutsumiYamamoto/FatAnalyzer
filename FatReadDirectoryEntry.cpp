#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

#include <cerrno>
#include <cstring>

#include "FatReadDirectoryEntry.h"




// Create a short name from a directory entry
std::string CreateShortName(
	const DirectoryEntry& entry)
{
	std::string name(
		entry.name,
		entry.name + 8);

	std::string ext(
		entry.name + 8,
		entry.name + 11);

	//文字列があって空白で終わている場合は空白を削除
	while (!name.empty() &&
		name.back() == ' ')
	{
		name.pop_back();
	}

	while (!ext.empty() &&
		ext.back() == ' ')
	{
		ext.pop_back();
	}

	//nameに.と拡張子を追加
	if (!ext.empty())
	{
		name += ".";
		name += ext;
	}

	return name;
}


// Get the cluster number from a directory entry
uint32_t GetClusterNumber(
	const DirectoryEntry& entry)
{
	return
		(static_cast<uint32_t>(
			entry.firstClusterHigh) << 16)
		|
		entry.firstClusterLow;
}



// Print information about a directory entry
void PrintDirectoryEntry(
	const DirectoryEntry& entry) {

	std::string filename =
		CreateShortName(entry);     // Create a short name from the directory entry

	uint32_t cluster =
		GetClusterNumber(entry);    // Get the cluster number from the directory entry

	constexpr uint8_t ATTR_DIRECTORY = 0x10;
	constexpr uint8_t ATTR_VOLUME_ID = 0x08;

	if (entry.attr & ATTR_VOLUME_ID)
	{
		std::cout << "[VOL] ";
	}
	else if (entry.attr & ATTR_DIRECTORY)
	{
		std::cout << "[DIR] ";
	}
	else
	{
		std::cout << "[FILE]";
	}

	std::cout
		<< "Name=" << filename
		<< " Attr=0x"
		<< std::hex
		<< static_cast<int>(entry.attr)
		<< std::dec
		<< " Size=" << entry.fileSize
		<< " Cluster=" << cluster
		<< " High=" << entry.firstClusterHigh
		<< " Low=" << entry.firstClusterLow
		<< std::endl;


}
