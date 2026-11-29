#pragma once

#include <fstream>
#include <string_view>
#include <cstdint>

namespace FileTransferServiceHelper
{
bool LookupAndOpenInFile(const std::string_view i_filePath, std::ifstream& o_fileP);

/*
Only call these functiond after LookupFile()
*/
bool GetFileSize(std::ifstream& i_fileP, uint64_t& o_size);

bool CreateDirAndOpenOutFile(const std::string_view i_filePath, std::ofstream& o_fileP);
};