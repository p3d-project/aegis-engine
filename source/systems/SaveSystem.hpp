/**
 * @file SaveSystem.hpp
 * @brief Manages game saves
 *
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once

#include "core/Logger.hpp"
#include "types/SaveTypes.hpp"
#include "utils/IOUtils.hpp"

#include <string>
#include <string_view>
#include <type_traits>

namespace aegis::save
{
/**
 * @brief Migrates an in-memory save structure's header version to @p currentVersion.
 * @tparam SaveT Trivially-copyable save structure with a `header.version` field.
 * @param saveData Pointer to the save structure to migrate.
 * @param currentVersion Target game version to stamp into the save header.
 * @return true on success, false if @p saveData is null.
 */
template <typename SaveT>
    requires std::is_trivially_copyable_v<SaveT>
bool migrateSaveVersion(SaveT* saveData, const GameVersion& currentVersion)
{
    if (saveData == nullptr)
    {
        logMessage(LogSeverity::ERROR, "Called with null saveData");
        return false;
    }
    saveData->header.version.majorVersion = currentVersion.majorVersion;
    saveData->header.version.minorVersion = currentVersion.minorVersion;
    saveData->header.version.patchVersion = currentVersion.patchVersion;
    return true;
}

/**
 * @brief Reads a save file from disk and migrates its version header if needed.
 * @tparam SaveT Trivially-copyable save structure with a `header.version` field.
 * @param saveData Destination buffer to populate with save data.
 * @param currentVersion Expected game version; triggers migrateSaveVersion() on mismatch.
 * @param savePath Path relative to the I/O base path (defaults to "save/save.sav").
 * @return true if the save was read (and migrated if needed), false on error.
 */
template <typename SaveT>
    requires std::is_trivially_copyable_v<SaveT>
bool readSave(SaveT* saveData, const GameVersion& currentVersion, std::string_view savePath = "save/save.sav")
{
    const std::string savePathStr(savePath);
    bool success = aegis::io::readFile<SaveT>(saveData, savePathStr);
    if (!success)
    {
        logMessage(LogSeverity::WARNING,
                   "Save file not found at " + aegis::io::getBasePath() + savePathStr + "; using default save data");
        if (saveData != nullptr)
        {
            saveData->header.version = currentVersion;
        }
        return false;
    }
    logMessage(LogSeverity::DEBUG, "Save data loaded successfully");

    // down the line, do checksum validation to ensure save file is not corrupted

    if (saveData->header.version != currentVersion)
    {
        bool res = migrateSaveVersion(saveData, currentVersion);
        if (!res)
        {
            logMessage(LogSeverity::ERROR, "Failed to migrate save file version");
            return false;
        }
        else
        {
            logMessage(LogSeverity::DEBUG, "Save version migrated to current game version");
        }
    }
    return true;
}

/**
 * @brief Writes a save structure atomically to disk.
 * @tparam SaveT Trivially-copyable save structure.
 * @param saveData Pointer to the save data to serialize.
 * @param savePath Path relative to the I/O base path (defaults to "save/save.sav").
 * @return true on success, false if writing failed.
 */
template <typename SaveT>
    requires std::is_trivially_copyable_v<SaveT>
bool writeSave(const SaveT* saveData, std::string_view savePath = "save/save.sav")
{
    const std::string savePathStr(savePath);
    bool success = aegis::io::writeFile<const SaveT>(saveData, savePathStr);
    if (!success)
    {
        logMessage(LogSeverity::ERROR, "Failed to write save data to " + aegis::io::getBasePath() + savePathStr);
        return false;
    }
    logMessage(LogSeverity::DEBUG, "Save data written successfully");
    return true;
}
} // namespace aegis::save
