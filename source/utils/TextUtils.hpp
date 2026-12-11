/**
 * @file TextUtils.hpp
 * @brief Font and text palette loading utilities.
 * @author Gregory Munroo (ggmini)
 */

#pragma once
#include "types/TextTypes.hpp"
#include "utils/IOUtils.hpp"
#include <cstdint>
#include <memory>
#include <string_view>

namespace aegis::text
{

/**
 * @brief Load a font from a file.
 * @param name Name of the font.
 * @param size Size of the font.
 * @return Owning pointer to the loaded font, or nullptr if loading failed.
 * @note This function assumes that the font files are located in the "fonts" directory and follow the naming convention "<name>/size-<size>".
 * @warning This function will halt the program if the regular font fails to load. If the bold font fails to load, it will simply set the boldLoaded flag to false and continue.
 */
std::unique_ptr<Font> loadFont(std::string_view name, int size);

/**
 * @brief Registers a game-specific override for the default text palette.
 * @param colors Pointer to RGB555 (ARGB16) palette entries to copy (nullptr or count == 0 clears any override).
 * @param count Number of palette entries to register.
 * @param startSlot Starting BG palette slot index (0..255). Defaults to 235 (TextColor::BLACK).
 * @note Takes effect on subsequent calls to loadDefaultPalette().
 */
void registerDefaultPalette(const uint16_t* colors, uint8_t count, uint8_t startSlot = 235);

/**
 * @brief Loads the predefined default palette (plus any registered game palette override) into main and sub BG palettes.
 */
void loadDefaultPalette();

/**
 * @brief Load a palette from a file.
 * @param paletteFilePath The path to the palette file.
 * @param sub Whether to load the palette for the sub screen.
 * @return true if the palette was loaded successfully, false otherwise.
 * @note This palette will apply for all text that is being drawn.
 */
bool loadPalette(std::string_view paletteFilePath, bool sub = false);

/**
 * @brief Load the font bitmap from a file.
 * @param path The path to the font bitmap file.
 * @return Pointer to the loaded font bitmap, or nullptr if loading failed.
 */
std::uint8_t* loadFontBitmap(std::string_view path);

/**
 * @brief Load the font metadata from a file.
 * @param path The path to the font metadata file.
 * @param font Pointer to the font to populate with metadata.
 * @param forBoldBitmap Whether the metadata being loaded is for the bold version of the font.
 * @return true if loading was successful, false otherwise.
 */
bool loadFontMetadata(std::string_view path, Font* font, bool forBoldBitmap = false);

/**
 * @brief Clear the text layer by filling the video buffer with black.
 * @param videoBuffer Pointer to the video buffer to clear.
 */
void clearScreen(uint16_t* videoBuffer);
} // namespace aegis::text
