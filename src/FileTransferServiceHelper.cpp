#include "FileTransferServiceHelper.h"

#include <assert.h>
#include <filesystem>

constexpr std::string_view k_whitelistFolder{"data"};
constexpr std::string_view k_clientFolder{"downloaded"};

static const std::string_view k_whitelistedFilePaths[]
{
    "1MB.bin",
    "100MB.bin",
    "chunk_exact.bin",
    "chunk_minus_1.bin",
    "chunk_plus_1.bin",
    "empty_0B.bin",
    "one_1B.bin",
    "two_chunks_exact.bin"
};

namespace FileTransferServiceHelper
{
bool LookupAndOpenInFile(const std::string_view i_filePath, std::ifstream& o_fileP)
{
    {
        bool found = false;
        for (std::string_view whitelistedFilePath : k_whitelistedFilePaths)
        {
            if (i_filePath == whitelistedFilePath)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            return false;
        }
    }

    std::filesystem::path path = std::filesystem::path(k_whitelistFolder) / i_filePath;
    o_fileP = std::ifstream(path, std::ios::binary);
    if (!o_fileP)
    {
        return false;
    }
    return true;
}

bool GetFileSize(std::ifstream& i_fileP, uint64_t& o_size)
{
    assert(i_fileP); // I should not carelessly call this with empty or failed i_fileP open

    std::streampos oldPos = i_fileP.tellg();
    i_fileP.seekg(0, std::ios::end);
    std::streampos posForSizeCheck = i_fileP.tellg();
    i_fileP.seekg(oldPos);

    if (posForSizeCheck == std::streampos(-1))
    {
        printf("[FileTransferServiceHelper] GetFileSize: Something's wrong.\n");
        return false;
    }
    o_size = static_cast<uint64_t>(posForSizeCheck);
    return true;
}

bool CreateDirAndOpenOutFile(const std::string_view i_filePath, std::ofstream& o_fileP)
{
    std::filesystem::path path = std::filesystem::path(k_clientFolder) / i_filePath;
    {
        std::error_code err;
        std::filesystem::create_directories(path.parent_path(), err);
        if (err)
        {
            printf("[FileTransferServiceHelper] CreateDirAndOpenOutFile cannot create folder: %s\n", err.message().c_str());
            return false;
        }
    }

    o_fileP = std::ofstream(path, std::ios::binary);
    if (!o_fileP)
    {
        printf("[FileTransferServiceHelper] CreateDirAndOpenOutFile std::ofstream failed.\n");
        return false;
    }
    return true;
}
}; // namespace FileTransferServiceHelper