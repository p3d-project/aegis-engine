/**
 * @file    IOUtils.cpp
 * @brief   Implements FAT filesystem and asset loading utilities.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 * @author  Gregory Munro (ggmini)
 */

#include "IOUtils.hpp"
#include "core/Logger.hpp"
#include "hal/System.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace aegis::io
{
namespace
{
std::string basePath;

FILE* openWithBasePath(const std::string& filePath, std::string& outResolvedPath)
{
    outResolvedPath = (!basePath.empty() && filePath.rfind(basePath, 0) != 0) ? (basePath + filePath) : filePath;
    return std::fopen(outResolvedPath.c_str(), "rb");
}

void* readFileToBuffer(const std::string& filePath, uint32_t* outSize)
{
    if (outSize)
    {
        *outSize = 0;
    }

    std::string resolvedPath;
    FILE* file = openWithBasePath(filePath, resolvedPath);
    if (!file)
    {
        return nullptr;
    }

    if (std::fseek(file, 0, SEEK_END) != 0)
    {
        std::fclose(file);
        return nullptr;
    }

    const long rawSize = std::ftell(file);
    std::rewind(file);

    if (rawSize <= 0)
    {
        std::fclose(file);
        return nullptr;
    }

    const uint32_t size = static_cast<uint32_t>(rawSize);
    void* buffer = std::malloc(size);
    if (!buffer)
    {
        logMessage(LogSeverity::ERROR, "malloc failed for: " + resolvedPath);
        std::fclose(file);
        return nullptr;
    }

    const size_t bytesRead = std::fread(buffer, 1, size, file);
    std::fclose(file);

    if (bytesRead != size)
    {
        logMessage(LogSeverity::ERROR, "fread failed for: " + resolvedPath);
        std::free(buffer);
        return nullptr;
    }

    if (outSize)
    {
        *outSize = size;
    }

    return buffer;
}
} // namespace

void setBasePath(std::string_view path)
{
    basePath = std::string(path);
}

const std::string& getBasePath()
{
    return basePath;
}

// TODO: update to not use malloc/free
void* loadToRAM(const std::string& filePath, uint32_t* outSize)
{
    return readFileToBuffer(filePath, outSize);
}

// TODO: update to not use malloc/free
void unloadFromRAM(void* buffer)
{
    // free memory
    if (buffer)
    {
        std::free(buffer);
    }
}

std::string getAssetFilePath(const std::string& path, const char* suffix)
{
    const std::string prefix = (!basePath.empty() && path.rfind(basePath, 0) != 0) ? basePath : std::string{};
    std::string directPath = prefix + path + suffix;

    FILE* file = std::fopen(directPath.c_str(), "rb");
    if (file)
    {
        std::fclose(file);
        return directPath;
    }

    size_t end = path.find_last_not_of('/');
    if (end == std::string::npos)
    {
        return directPath;
    }

    size_t slash = path.find_last_of('/', end);
    std::string leaf =
        path.substr(slash == std::string::npos ? 0 : slash + 1, end - (slash == std::string::npos ? 0 : slash + 1) + 1);
    return prefix + path.substr(0, end + 1) + "/" + leaf + suffix;
}

// TODO: update to not use malloc/free
void* openFile(const std::string& filePath)
{
    return readFileToBuffer(filePath, nullptr);
}

// TODO: update to not use malloc/free
void* openFile(const std::string& filePath, uint32_t& size)
{
    return readFileToBuffer(filePath, &size);
}

FileBuffer openFileBuffer(const std::string& filePath)
{
    uint32_t size = 0;
    void* ptr = openFile(filePath, size);
    return FileBuffer(ptr, size);
}

FileBuffer openAssetFileBuffer(const std::string& path, const char* suffix)
{
    const std::string prefix = (!basePath.empty() && path.rfind(basePath, 0) != 0) ? basePath : std::string{};
    uint32_t size = 0;
    if (void* ptr = readFileToBuffer(prefix + path + suffix, &size))
    {
        return FileBuffer(ptr, size);
    }

    const size_t end = path.find_last_not_of('/');
    if (end == std::string::npos)
    {
        return FileBuffer{};
    }

    const size_t slash = path.find_last_of('/', end);
    const std::string leaf =
        path.substr(slash == std::string::npos ? 0 : slash + 1, end - (slash == std::string::npos ? 0 : slash + 1) + 1);
    void* ptr = readFileToBuffer(prefix + path.substr(0, end + 1) + "/" + leaf + suffix, &size);
    return FileBuffer(ptr, size);
}

FileBuffer decompressLzssBuffer(const void* src, uint32_t srcSize)
{
    if (src == nullptr || srcSize < 4u)
    {
        return FileBuffer{};
    }
    const auto* header = static_cast<const uint8_t*>(src);
    if (header[0] != 0x10u)
    {
        return FileBuffer{};
    }
    const uint32_t uncompressedSize = static_cast<uint32_t>(header[1]) | (static_cast<uint32_t>(header[2]) << 8) |
                                      (static_cast<uint32_t>(header[3]) << 16);
    if (uncompressedSize == 0u)
    {
        return FileBuffer{};
    }
    void* dst = std::malloc(uncompressedSize);
    if (dst == nullptr)
    {
        return FileBuffer{};
    }
    if (!aegis::hal::decompressLzss(src, srcSize, dst, uncompressedSize))
    {
        std::free(dst);
        return FileBuffer{};
    }
    return FileBuffer(dst, uncompressedSize);
}
} // namespace aegis::io
