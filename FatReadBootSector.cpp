


#include <iostream>
#include <fstream>
#include <iomanip>
#include <cstdint>
#include <string>
#include <vector>
#include <set>

#include <cerrno>
#include <cstring>

#include "FatReadBootSector.h"


// Print information about the boot sector
void PrintBootSectorInfo(
    const FAT32BootSector& boot)
{
    std::cout
        << "\n===== Bios Parameter Block =====\n";

    std::cout
        << std::hex
        << "Jmp Boot            : "
        << static_cast<int>(boot.jumpBoot[0])
        << ", " << static_cast<int>(boot.jumpBoot[1])
        << ", " << static_cast<int>(boot.jumpBoot[2])
        << std::endl;

    std::cout
        << "OEM Name            : "
        << std::string(boot.oemName, 8)
        << std::endl;


    std::cout
        << std::dec
        << "Bytes Per Sector    : "
        << boot.bytesPerSector
        << std::endl;

    std::cout
        << std::dec
        << "Sectors Per Cluster : "
        << static_cast<int>(boot.sectorsPerCluster)
        << std::endl;

    std::cout
        << std::hex
        << "Reserved Sectors Cnt: "
        << boot.reservedSectorCount
        << std::endl;

    std::cout
        << "Number Of FATs      : "
        << static_cast<int>(boot.numFATs)
        << std::endl;

    std::cout
        << "rootEntryCount      : "
        << boot.rootEntryCount
        << std::endl;

    std::cout
        << "Total Sectors 16    : "
        << boot.totalSectors16
        << std::endl;

    std::cout
        << std::hex
        << "Media               : "
        << static_cast<int>(boot.media)
        << std::endl;

    std::cout
        << std::dec
        << "FAT Size 16         : "
        << boot.fatSize16
        << std::endl;

    std::cout
        << "Sectors Per Track   : "
        << boot.sectorsPerTrack
        << std::endl;

    std::cout
        << "Number Of Heads     : "
        << boot.numberOfHeads
        << std::endl;

    std::cout
        << "Hidden Sectors      : "
        << boot.hiddenSectors
        << std::endl;

    std::cout
        << "Total Sectors 32    : "
        << boot.totalSectors32
        << std::endl;


    // FAT32 specific fields
    std::cout << "===== FAT32 specific fields:" << std::endl;

    std::cout
        << "Sectors Per FAT     : "
        << boot.fatSize32
        << std::endl;

    std::cout
        << "Ext Flags           : "
        << boot.extFlags
        << std::endl;

    std::cout
        << "FS Version          : "
        << boot.fsVersion
        << std::endl;

    std::cout
        << "Root Cluster        : "
        << boot.rootCluster
        << std::endl;

    std::cout
        << "FS Info             : "
        << boot.fsInfo
        << std::endl;

    std::cout
        << "Backup Boot Sector  : "
        << boot.backupBootSector
        << std::endl;

    std::cout
        << "Drive Number        : "
        << static_cast<int>(boot.driveNumber)
        << std::endl;

    std::cout
        << "Boot Signature      : "
        << std::hex
        << static_cast<int>(boot.bootSignature)
        << std::endl;

    std::cout
        << "Volume ID           : "
        << std::hex
        << boot.volumeID
        << std::endl;

    std::cout
        << "Volume Label        : "
        << std::string(boot.volumeLabel, 11)
        << std::endl;

    std::cout
        << "File System Type    : "
        << std::string(boot.fileSystemType, 8)
        << std::endl;

    std::cout
        << "Boot Code           : "
        << std::hex
        << std::setfill('0')
        << std::setw(2)
        << static_cast<int>(boot.bootCode[0])
        << " "
        << std::setw(2)
        << static_cast<int>(boot.bootCode[1])
        << " "
        << std::setw(2)
        << static_cast<int>(boot.bootCode[2])
        << " "
        << std::setw(2)
        << static_cast<int>(boot.bootCode[3])
        << std::endl;


    std::cout
        << "Boot Sector Signature: "
        << std::hex
        << boot.bootSectorSignature
        << std::endl;






    std::cout
        << "sizeof(FAT32BootSector) = "
        << std::dec
        << sizeof(FAT32BootSector)
        << std::endl;


}


int ReadBootSector()
{
    std::cout
        << "\n===== SHOW BOOT SECTOR ====="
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


    PrintBootSectorInfo(boot);  // Print the boot sector information

    return 0;

}
