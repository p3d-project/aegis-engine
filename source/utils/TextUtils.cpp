/**
 * @file    TextUtils.cpp
 * @brief   Implements font palette and text utility helpers.
 * @author  Gregory Munro (ggmini)
 */

#include "TextUtils.hpp"
#include "core/Logger.hpp"
#include "hal/Display2D.hpp"
#include "types/Types.hpp"
#include <algorithm>
#include <cstring>
#include <sstream>

namespace aegis::text
{
namespace
{
int extractIntValue(const std::string& line, const std::string& key)
{
    std::size_t keyPos = line.find(key);
    if (keyPos == std::string::npos)
    {
        return 0;
    }

    const std::size_t dataStart = keyPos + key.size();
    if (dataStart >= line.size())
    {
        return 0;
    }

    char* endPtr = nullptr;
    long val = std::strtol(line.c_str() + dataStart, &endPtr, 10);
    if (endPtr == line.c_str() + dataStart)
    {
        logMessage(LogSeverity::WARNING, "Failed to parse int value for key: " + key);
        return 0;
    }

    return static_cast<int>(val);
}

constexpr uint16_t makeRgb555(uint8_t r5, uint8_t g5, uint8_t b5)
{
    return static_cast<uint16_t>((r5 & 0x1Fu) | ((g5 & 0x1Fu) << 5) | ((b5 & 0x1Fu) << 10) | (1u << 15));
}

// Helper constexpr to convert 8-bit RGB values to 5-bit RGB values for the Nintendo DS
constexpr uint16_t ndsRgb(uint8_t r, uint8_t g, uint8_t b)
{
    return makeRgb555(static_cast<uint8_t>(r >> 3), static_cast<uint8_t>(g >> 3), static_cast<uint8_t>(b >> 3));
}

constexpr uint8_t kDefaultPaletteStart = 235;
constexpr uint8_t kDefaultPaletteCount = 21;

AE_DTCM_DATA const uint16_t kDefaultPalette[kDefaultPaletteCount] = {
    makeRgb555(0, 0, 0),    // Black         235
    makeRgb555(31, 31, 31), // White         236
    ndsRgb(64, 192, 255),   // Accent 1      237
    ndsRgb(48, 152, 224),   // Accent 2      238
    ndsRgb(28, 118, 55),    // Dark Green    239
    ndsRgb(0, 69, 40),      // Darker Green  240
    ndsRgb(4, 34, 18),      // Darkest Green 241
    ndsRgb(121, 206, 255),  // Light Blue    242
    ndsRgb(9, 137, 253),    // Rich Blue     243
    ndsRgb(0, 104, 208),    // Dark Blue     244
    ndsRgb(0, 44, 208),     // Navy Blue     245
    ndsRgb(0, 0, 36),       // Darkest Blue  246
    ndsRgb(245, 198, 164),  // Light Orange  247
    ndsRgb(198, 164, 245),  // Light Purple  248
    makeRgb555(31, 0, 0),   // Red           249
    makeRgb555(0, 31, 0),   // Green         250
    makeRgb555(0, 0, 31),   // Blue          251
    makeRgb555(31, 31, 0),  // Yellow        252
    makeRgb555(31, 0, 31),  // Magenta       253
    makeRgb555(0, 31, 31),  // Cyan          254
    makeRgb555(15, 15, 15), // Gray          255
};

uint16_t registeredPalette[256] = {};
uint8_t registeredPaletteStart = 0;
uint16_t registeredPaletteCount = 0;
} // namespace

std::unique_ptr<Font> loadFont(std::string_view name, int size)
{
    if (name.empty())
    {
        logMessage(LogSeverity::FATAL, "name cannot be empty");
    }

    auto font = std::make_unique<Font>();
    std::string fullPath = "fonts/" + std::string(name) + "/size-" + std::to_string(size);

    std::string fontBitmapPath = fullPath + ".img.bin";
    font->bitmap = loadFontBitmap(fontBitmapPath);
    if (!font->bitmap)
    {
        logMessage(LogSeverity::FATAL, "Failed to load font bitmap from \n" + fullPath + ".img.bin");
    }

    std::string fontMetadataPath = fullPath + ".fnt";
    if (!loadFontMetadata(fontMetadataPath, font.get()))
    {
        logMessage(LogSeverity::FATAL, "Failed to load font metadata from \n" + fullPath + ".fnt");
    }

    std::string fontBitmapBoldPath = fullPath + "-bold.img.bin";
    std::string fontMetadataBoldPath = fullPath + "-bold.fnt";
    font->bitmapBold = loadFontBitmap(fontBitmapBoldPath);
    if (!font->bitmapBold || !loadFontMetadata(fontMetadataBoldPath, font.get(), true))
    {
        font->boldLoaded = false;
        free(font->bitmapBold);
        font->bitmapBold = nullptr;
    }
    else
    {
        font->boldLoaded = true;
    }

    return font;
}

void registerDefaultPalette(const uint16_t* colors, uint8_t count, uint8_t startSlot)
{
    if (colors == nullptr || count == 0)
    {
        registeredPaletteCount = 0;
        registeredPaletteStart = 0;
        return;
    }

    const uint16_t maxSlots = static_cast<uint16_t>(256u - startSlot);
    const uint16_t copyCount = std::min<uint16_t>(count, maxSlots);
    std::memcpy(registeredPalette, colors, copyCount * sizeof(uint16_t));
    registeredPaletteStart = startSlot;
    registeredPaletteCount = copyCount;
}

void loadDefaultPalette()
{
    for (uint8_t i = 0; i < kDefaultPaletteCount; ++i)
    {
        aegis::hal::setBgPaletteColor(
            aegis::hal::Screen::BOTH, static_cast<uint8_t>(kDefaultPaletteStart + i), kDefaultPalette[i]);
    }

    for (uint16_t i = 0; i < registeredPaletteCount; ++i)
    {
        aegis::hal::setBgPaletteColor(
            aegis::hal::Screen::BOTH, static_cast<uint8_t>(registeredPaletteStart + i), registeredPalette[i]);
    }
}

bool loadPalette(std::string_view path, bool sub)
{
    if (path.empty())
    {
        logMessage(LogSeverity::WARNING, "Palette path cannot be empty");
        return false;
    }

    std::string pathStr(path);
    FileBuffer buffer = aegis::io::openFileBuffer(pathStr);
    if (buffer.get() == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Failed to load palette from: " + pathStr);
        return false;
    }

    const uint32_t copyBytes = std::min<uint32_t>(buffer.length(), 256u * sizeof(uint16_t));
    std::uint16_t* fontPalette = reinterpret_cast<std::uint16_t*>(buffer.get());
    aegis::hal::uploadBgPalette(sub ? aegis::hal::Screen::SUB : aegis::hal::Screen::MAIN, fontPalette, copyBytes);

    return true;
}

std::uint8_t* loadFontBitmap(std::string_view path)
{
    if (path.empty())
    {
        logMessage(LogSeverity::WARNING, "Font bitmap path cannot be empty");
        return nullptr;
    }

    std::string pathStr(path);
    FileBuffer buffer = aegis::io::openFileBuffer(pathStr);
    if (buffer.get() == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Failed to load font bitmap from: " + pathStr);
        return nullptr;
    }

    return reinterpret_cast<std::uint8_t*>(buffer.release());
}

bool loadFontMetadata(std::string_view path, Font* font, bool forBoldBitmap)
{
    if (path.empty())
    {
        logMessage(LogSeverity::WARNING, "Font metadata path cannot be empty");
        return false;
    }

    if (font == nullptr)
    {
        logMessage(LogSeverity::ERROR, "Font cannot be nullptr");
        return false;
    }

    std::string pathStr(path);
    FileBuffer buffer = aegis::io::openFileBuffer(pathStr);
    if (buffer.get() == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Failed to load font metadata from: " + pathStr);
        return false;
    }

    std::string content(reinterpret_cast<char*>(buffer.get()), buffer.length());

    std::istringstream iss(content);
    std::string line;
    while (std::getline(iss, line))
    {
        if (line.starts_with("common ") && !forBoldBitmap)
        {
            font->lineHeight = extractIntValue(line, "lineHeight=");
            font->bitmapWidth = extractIntValue(line, "scaleW=");
            font->bitmapHeight = extractIntValue(line, "scaleH=");
            continue;
        }

        // if there's no character in this line, move to the next
        if (!line.starts_with("char "))
        {
            continue;
        }

        const int charID = extractIntValue(line, "id=");
        if (charID < 0 || charID >= 256)
        {
            continue;
        }

        Glyph glyph{};
        glyph.xPos = extractIntValue(line, "x=");
        glyph.yPos = extractIntValue(line, "y=");
        glyph.width = extractIntValue(line, "width=");
        glyph.height = extractIntValue(line, "height=");
        glyph.xOffset = extractIntValue(line, "xoffset=");
        glyph.yOffset = extractIntValue(line, "yoffset=");
        if (forBoldBitmap)
        {
            font->boldGlyphs[charID] = glyph;
        }
        else
        {
            font->glyphs[charID] = glyph;
        }
    }

    return true;
}

void clearScreen(uint16_t* videoBuffer)
{
    if (videoBuffer == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Called with null videoBuffer");
        return;
    }
    // Use volatile 16-bit halfword writes so GCC -O2 does not turn this into memset() on NDS VRAM.
    volatile uint16_t* dst = videoBuffer;
    constexpr std::size_t halfWords = (256u * 192u) / sizeof(uint16_t);
    for (std::size_t i = 0; i < halfWords; ++i)
    {
        dst[i] = 0;
    }
}
} // namespace aegis::text
