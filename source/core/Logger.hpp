/**
 * @file Logger.hpp
 * @brief Util to handle error logging
 * @author Taha Rashid (TheBossT910 / thebosst)
 */

#pragma once
#include <cstdint>
#include <cstdio>
#include <source_location>
#include <string_view>

#ifdef DEBUG
#undef DEBUG
#endif

enum class LogSeverity
{
    DEBUG,
    WARNING,
    ERROR,
    FATAL,
};

/**
 * @brief Logs a diagnostic message and halts only for fatal messages
 *
 * @warning Fatal severity will freeze the program when called
 *
 * @param severity the log severity level
 * @param message the message to print
 * @param location the calling code's location, captured automatically; don't pass it
 */
void logMessage(LogSeverity severity,
                std::string_view message,
                std::source_location location = std::source_location::current());

/**
 * @brief Clears the log file for a fresh game session
 */
void clearLog();

/**
 * @brief Sets the base filesystem path where log.txt is written (defaults to "fat:/data/")
 */
void setLogBasePath(std::string_view basePath);

/**
 * @brief Sets an external frame counter pointer for log timestamps (optional)
 */
void setLogFrameSource(const volatile int32_t* frameSource);
