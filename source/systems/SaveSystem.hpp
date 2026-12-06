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
#include <type_traits>

namespace aegis::save
{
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

template <typename SaveT>
    requires std::is_trivially_copyable_v<SaveT>
bool readSave(SaveT* saveData, const GameVersion& currentVersion, std::string savePath = "save/save.sav")
{
    bool success = aegis::io::readFile<SaveT>(saveData, savePath);
    if (!success)
    {
        logMessage(LogSeverity::WARNING,
                   "Save file not found at " + aegis::io::getBasePath() + savePath + "; using default save data");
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

template <typename SaveT>
    requires std::is_trivially_copyable_v<SaveT>
bool writeSave(SaveT* saveData, std::string savePath = "save/save.sav")
{
    bool success = aegis::io::writeFile<SaveT>(saveData, savePath);
    if (!success)
    {
        logMessage(LogSeverity::ERROR, "Failed to write save data to " + aegis::io::getBasePath() + savePath);
        return false;
    }
    logMessage(LogSeverity::DEBUG, "Save data written successfully");
    return true;
}
} // namespace aegis::save
