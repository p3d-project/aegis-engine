/**
 * @file IOUtils.hpp
 * @brief Filesystem and asset loading utilities
 *
 * @author Taha Rashid (TheBossT910 / thebosst)
 * @author Gregory Munroo (ggmini)
 */

#pragma once
#include "core/Logger.hpp"
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <type_traits>

/**
 * @brief Owns a heap-allocated file buffer and its length.
 *
 * FileBuffer releases its data when destroyed. It is move-only so ownership
 * cannot be accidentally shared or double-freed.
 */
class FileBuffer
{
  public:
    /**
     * @brief Constructs an empty file buffer.
     */
    FileBuffer() = default;

    /**
     * @brief Constructs a file buffer that takes ownership of @p data.
     * @param data Heap-allocated file data owned by this object.
     * @param size Size of @p data in bytes.
     */
    FileBuffer(void* data, uint32_t size) : data(data), size(size)
    {
    }

    /**
     * @brief Releases the owned file data.
     */
    ~FileBuffer()
    {
        std::free(data);
    }

    /**
     * @brief Copy construction is disabled to preserve unique ownership.
     */
    FileBuffer(const FileBuffer&) = delete;

    /**
     * @brief Copy assignment is disabled to preserve unique ownership.
     */
    FileBuffer& operator=(const FileBuffer&) = delete;

    /**
     * @brief Transfers ownership from another file buffer.
     * @param other Buffer whose data ownership is transferred.
     */
    FileBuffer(FileBuffer&& other) noexcept : data(other.data), size(other.size)
    {
        other.data = nullptr;
        other.size = 0;
    }

    /**
     * @brief Releases current data and transfers ownership from another buffer.
     * @param other Buffer whose data ownership is transferred.
     * @return This buffer after ownership has been transferred.
     */
    FileBuffer& operator=(FileBuffer&& other) noexcept
    {
        if (this != &other)
        {
            std::free(data);
            data = other.data;
            size = other.size;
            other.data = nullptr;
            other.size = 0;
        }
        return *this;
    }

    /**
     * @brief Gets the owned file data without transferring ownership.
     * @return Pointer to the file data, or nullptr if the buffer is empty.
     */
    void* get() const
    {
        return data;
    }

    /**
     * @brief Gets the file data length.
     * @return Size of the file data in bytes.
     */
    uint32_t length() const
    {
        return size;
    }

    /**
     * @brief Releases the file data to the caller.
     * @return The previously owned data pointer, or nullptr if empty.
     * @note The caller becomes responsible for releasing the returned pointer.
     */
    void* release()
    {
        void* result = data;
        data = nullptr;
        size = 0;
        return result;
    }

  private:
    void* data = nullptr;
    uint32_t size = 0;
};

namespace aegis::io
{
/**
 * @brief Sets the base filesystem path prepended to relative asset paths.
 * @param path Base directory path (e.g. "nitro:/" or "fat:/").
 */
void setBasePath(std::string_view path);

/**
 * @brief Gets the currently configured base filesystem path.
 * @return Reference to the base path string.
 */
const std::string& getBasePath();

/**
     * @brief Reads raw data of type T from a file into @p data.
     * @tparam T Trivially-copyable type to read into.
     * @param data Object to read into.
     * @param filePath Path relative to the base path.
     * @return true on success, false if the file could not be opened.
     */
template <typename T>
    requires std::is_trivially_copyable_v<T>
bool readFile(T* data, std::string filePath)
{
    if (data == nullptr)
    {
        logMessage(LogSeverity::ERROR, "Called with null destination buffer");
        return false;
    }

    // open file
    std::string path = getBasePath() + filePath;
    FILE* file = fopen(path.c_str(), "rb");
    if (!file)
    {
        logMessage(LogSeverity::WARNING, "Failed to open file for read: " + path);
        return false;
    }

    // read data
    size_t readCount = fread(data, sizeof(T), 1, file);
    if (readCount != 1)
    {
        logMessage(LogSeverity::ERROR, "Failed to read expected data from: " + path);
        fclose(file);
        return false;
    }

    // close file
    fclose(file);

    return true;
}

/**
     * @brief Writes raw data of type T to a file, atomically via a temp file.
     * @tparam T Trivially-copyable type to write.
     * @param data Object to write.
     * @param filePath Path relative to the base path.
     * @return true on success, false if the temp file could not be opened.
     */
template <typename T>
    requires std::is_trivially_copyable_v<T>
bool writeFile(T* data, std::string filePath)
{
    if (data == nullptr)
    {
        logMessage(LogSeverity::ERROR, "Called with null source data");
        return false;
    }

    // open file
    std::string tempPath = getBasePath() + filePath + ".tmp";
    std::string path = getBasePath() + filePath;

    FILE* file = fopen(tempPath.c_str(), "wb");
    if (!file)
    {
        logMessage(LogSeverity::ERROR, "Failed to open temporary file for write: " + tempPath);
        return false;
    }

    // write data
    size_t written = fwrite(data, sizeof(T), 1, file);
    if (written != 1)
    {
        logMessage(LogSeverity::ERROR, "Failed to write complete data to: " + tempPath);
        fclose(file);
        return false;
    }

    // close file
    if (std::fclose(file) != 0)
    {
        logMessage(LogSeverity::ERROR, "Failed to close temporary file: " + tempPath);
        std::remove(tempPath.c_str());
        return false;
    }

    // replace old file with new file (fall back to remove+rename on filesystems where rename fails if dest exists)
    if (std::rename(tempPath.c_str(), path.c_str()) != 0)
    {
        std::remove(path.c_str());
        if (std::rename(tempPath.c_str(), path.c_str()) != 0)
        {
            logMessage(LogSeverity::ERROR, "Failed to replace file: " + path);
            std::remove(tempPath.c_str());
            return false;
        }
    }

    return true;
}

/**
     * @brief Loads an entire file into a buffer.
     * @param filePath Path relative to the base path.
     * @param outSize Optional. Receives the loaded size in bytes (0 on failure).
     * @return Pointer to the loaded data, or nullptr on failure.
     */
void* loadToRAM(const std::string& filePath, uint32_t* outSize);

/**
     * @brief Releases a buffer previously returned by loadToRAM().
     * @param buffer Pointer to release. Safe to call with nullptr.
     */
void unloadFromRAM(void* buffer);

/**
     * @brief Open a file and return a pointer to its contents.
     * @param path The path to the file to open.
     * @return Pointer to the contents of the file, or nullptr if opening failed.
     */
void* openFile(const std::string& path);

/**
     * @brief Open a file and return a pointer to its contents, along with the size of the file.
     * @param path The path to the file to open.
     * @param size Reference to a variable to store the size of the file.
     * @return Pointer to the contents of the file, or nullptr if opening failed.
     * @note This function is useful when you need to know the size of the file being opened.
     */
void* openFile(const std::string& path, uint32_t& size);

/**
 * @brief Opens a file relative to the base path and returns its contents in a RAII FileBuffer.
 * @param path Path relative to the base path.
 * @return Owning FileBuffer containing the file contents, or an empty FileBuffer on failure.
 */
FileBuffer openFileBuffer(const std::string& path);

/**
 * @brief Opens a flat or directory-grouped asset file in a single open attempt (with fallback), avoiding redundant
 *        probe fopen/fclose calls on SD/NitroFS.
 * @param path   Relative or base-prefixed asset path, e.g. "graphics/bg".
 * @param suffix File extension suffix, e.g. ".img.bin".
 * @return Owning FileBuffer containing the file contents, or an empty FileBuffer on failure.
 */
FileBuffer openAssetFileBuffer(const std::string& path, const char* suffix);

/**
 * @brief Decompresses a Nintendo LZ77 (0x10 header) buffer into a newly allocated RAII FileBuffer.
 * @param src Pointer to compressed payload starting with 0x10 header.
 * @param srcSize Size of compressed payload in bytes.
 * @return Owning FileBuffer with decompressed bytes, or an empty FileBuffer on failure.
 */
FileBuffer decompressLzssBuffer(const void* src, uint32_t srcSize);

/**
     * @brief Resolves the on-disk path for an asset, allowing it to be stored either
     * as a flat file or grouped in its own subdirectory.
     *
     * Tries `basePath + path + suffix` first. If that file doesn't exist, falls back
     * to treating @p path as a directory and looking for `<path>/<leaf>` + suffix,
     * where `<leaf>` is the last path component (e.g. "textures/rock" ->
     * "textures/rock/rock" + suffix). This lets related asset files (e.g. multiple
     * suffixes for one logical asset) be grouped in a subfolder when needed.
     *
     * @note The fallback path is returned unconditionally, without checking it
     * actually exists.
     *
     * @param path   Relative asset path, e.g. "textures/rock".
     * @param suffix Suffix/extension to append, e.g. ".img.bin".
     * @return std::string Resolved file path.
     */
std::string getAssetFilePath(const std::string& path, const char* suffix);
} // namespace aegis::io
