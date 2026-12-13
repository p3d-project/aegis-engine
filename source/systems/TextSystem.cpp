/**
 * @file    TextSystem.cpp
 * @brief   Implements bitmap glyph blitting and text formatting commands.
 * @author  Gregory Munro (ggmini)
 */

#include "TextSystem.hpp"
#include "TextLayout.hpp"
#include "components/TextLayer.hpp"
#include "core/Logger.hpp"
#include <cstdint>

#include <algorithm>
#include <cstring>

void TextSystem::drawText(const std::string& text,
                          Font* font,
                          uint16_t* videoBuffer,
                          int startX,
                          int startY,
                          int color,
                          int letterSpacing,
                          int lineSpacing,
                          int spaceWidth,
                          int xBoundary)
{
    if (!font || !videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called with null font or videoBuffer");
        return;
    }

    Text textObj =
        makeText(text, font, videoBuffer, startX, startY, color, letterSpacing, lineSpacing, spaceWidth, xBoundary);

    while (textObj.cursorPos < static_cast<int>(textObj.content.size()))
    {
        drawNextFromText(&textObj);
        textObj.cursorPos++;
    }
}

void TextSystem::appearText(std::unique_ptr<Text>& appearingText,
                            const std::string& content,
                            Font* font,
                            uint16_t* videoBuffer,
                            int startX,
                            int startY,
                            int color,
                            int letterSpacing,
                            int lineSpacing,
                            int spaceWidth,
                            int maxX,
                            int maxY,
                            bool hyphenate)
{
    if (!font || !videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called with null font or videoBuffer");
        return;
    }

    if (appearingText != nullptr)
    {
        appearingText.reset();
    }
    appearingText = std::make_unique<Text>(makeText(
        content, font, videoBuffer, startX, startY, color, letterSpacing, lineSpacing, spaceWidth, maxX, maxY));
    appearingText->hyphenate = hyphenate;
}

void TextSystem::appearTextSkip(Text* appearingText)
{
    if (appearingText != nullptr)
    {
        while (appearingText->cursorPos < (int)appearingText->content.size() && !appearingText->pageBreak)
        {
            drawNextFromText(appearingText);
            if (!appearingText->pageBreak)
            {
                appearingText->cursorPos++;
            }
        }
    }
}

bool TextSystem::appearTextPaused(const Text* appearingText) const
{
    return appearingText != nullptr && appearingText->pageBreak;
}

void TextSystem::appearTextNextPage(Text* appearingText)
{
    if (!appearTextPaused(appearingText))
    {
        return;
    }

    clearArea(appearingText->videoBuffer,
              appearingText->startX,
              appearingText->startY,
              appearingText->maxX - appearingText->startX,
              appearingText->maxY - appearingText->startY);
    appearingText->cursorX = appearingText->startX;
    appearingText->cursorY = appearingText->startY;
    appearingText->counter = 0;
    appearingText->pageBreak = false;
}

bool TextSystem::appearTextDone(const Text* appearingText) const
{
    if (appearingText == nullptr)
    {
        return true;
    }
    if (appearingText->cursorPos >=
        (int)appearingText->content.size()) // not really sure if this is needed but it should be safe to check anyway
    {
        return true;
    }
    return false;
}

AE_ITCM_CODE void TextSystem::drawGlyph(const Glyph& glyph,
                                        Font* font,
                                        uint16_t* videoBuffer,
                                        int cursorX,
                                        int cursorY,
                                        int color,
                                        bool bold,
                                        bool italic,
                                        bool underline)
{
    if (!font || !videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called with null font or videoBuffer");
        return;
    }

    const std::uint8_t* activeBitmap =
        (bold && font->boldLoaded && font->bitmapBold != nullptr) ? font->bitmapBold : font->bitmap;
    if (activeBitmap == nullptr)
    {
        return;
    }

    for (int y = 0; y < glyph.height; y++)
    {
        int distY = italic ? glyph.height - 1 - y : 0; /// Distance from baseline
        int italicOffset =
            italic ? (distY * SLANT_FACTOR) >> 8 : 0; /// Integer math equivalent of distY * (SLANT_FACTOR/256)
        for (int x = 0; x < glyph.width; x++)
        {
            int bitmapX = glyph.xPos + x;
            int bitmapY = glyph.yPos + y;
            int bitmapIndex = bitmapY * font->bitmapWidth + bitmapX;

            if (bitmapIndex < 0 || bitmapIndex >= font->bitmapWidth * font->bitmapHeight)
            {
                logMessage(LogSeverity::ERROR, "Bitmap index out of bounds");
                continue;
            }

            int pixelValue = activeBitmap[bitmapIndex];
            if (pixelValue > 0)
            {
                int screenX = cursorX + x + italicOffset;
                int screenY = cursorY + glyph.yOffset + y;
                if (screenX >= 0 && screenX < 256 && screenY >= 0 && screenY < 192)
                {
                    drawPixel(videoBuffer, screenX, screenY, color);
                }
            }
        }
    }
    if (underline)
    {
        int underlineY = cursorY + font->lineHeight - 2; /// Position the underline just below the glyph
        for (int x = 0; x < glyph.width; x++)
        {
            int screenX = cursorX + x;
            if (screenX >= 0 && screenX < 256 && underlineY >= 0 && underlineY < 192)
            {
                drawPixel(videoBuffer, screenX, underlineY, color);
            }
        }
    }
}

AE_ITCM_CODE void TextSystem::clearArea(uint16_t* videoBuffer, int x, int y, int width, int height)
{
    if (!videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called with null videoBuffer");
        return;
    }

    for (int row = 0; row < height; ++row)
    {
        int rowStart = x;
        int rowEnd = x + width;
        int pixelY = y + row;

        if (pixelY < 0 || pixelY >= 192)
        {
            continue;
        }

        rowStart = std::max(rowStart, 0);
        rowEnd = std::min(rowEnd, 256);
        if (rowStart < rowEnd)
        {
            // Clear unaligned edge pixels individually, then zero-fill the aligned halfword span.
            if (rowStart % 2 != 0)
            {
                drawPixel(videoBuffer, rowStart, pixelY, static_cast<int>(TextColor::TRANSPARENT));
                ++rowStart;
            }
            if (rowEnd % 2 != 0)
            {
                --rowEnd;
                drawPixel(videoBuffer, rowEnd, pixelY, static_cast<int>(TextColor::TRANSPARENT));
            }

            if (rowStart < rowEnd)
            {
                // Use volatile 16-bit halfword writes so GCC -O2 does not turn this into memset()
                // (NDS VRAM does not support 8-bit STRB writes on 2-byte-aligned addresses).
                volatile uint16_t* dst = videoBuffer + (pixelY * 256 + rowStart) / 2;
                const int halfWords = (rowEnd - rowStart) / 2;
                for (int i = 0; i < halfWords; ++i)
                {
                    dst[i] = 0;
                }
            }
        }
    }
}

void TextSystem::drawNextFromText(Text* text)
{
    unsigned char c = text->content[text->cursorPos];

    ///Handle Newline
    if (c == '\n')
    {
        text->cursorX = text->startX;
        text->cursorY += text->font->lineHeight + text->lineSpacing;
    }
    else if (c == ' ')
    {
        if (text->cursorX == text->startX)
        {
            return; /// Don't add a space at the beginning of a line
        }
        if (TextLayout::shouldWrapWord(*text))
        {
            text->cursorX = text->startX;
            text->cursorY += text->font->lineHeight + text->lineSpacing;
        }
        else
        {
            if (text->underline)
            {
                underlineGap(text->cursorX,
                             text->cursorY + text->font->lineHeight - 2,
                             text->spaceWidth,
                             text->videoBuffer,
                             text->activeColor);
            }
            text->cursorX += text->spaceWidth;
        }
    }
    else if (c == kTextInstructionMarker) /// Handle special instructions for text formatting
    {
        c = getNextChar(text);
        if (c == static_cast<uint8_t>(TextOpcode::COLOR_CHANGE)) /// Color change
        {
            c = getNextChar(text);
            if (c == kTextColorReset) /// Reset to base color
            {
                text->activeColor = text->baseColor;
            }
            else
            {
                text->activeColor = static_cast<int>(c);
            }
        }
        else if (c == static_cast<uint8_t>(TextOpcode::STYLE_CHANGE))
        {
            c = getNextChar(text);
            TextLayout::applyStyle(*text->font, c, text->bold, text->italic, text->underline);
        }
    }
    else if (text->font->glyphs[c].width == 0)
    {
        text->cursorX += text->spaceWidth; /// If the glyph width is 0, skip it (char has not been defined in the font)
    }
    else
    {
        /// Pause on the current character; it is drawn once the next page starts
        if (TextLayout::pageFull(*text))
        {
            return;
        }

        Glyph g = text->bold ? text->font->boldGlyphs[c] : text->font->glyphs[c];

        const int oldX = text->cursorX;
        const int oldY = text->cursorY;
        if (TextLayout::prepareGlyph(*text, g))
        {
            const Glyph& hyphen = text->bold ? text->font->boldGlyphs['-'] : text->font->glyphs['-'];
            drawGlyph(hyphen,
                      text->font,
                      text->videoBuffer,
                      oldX,
                      oldY,
                      text->activeColor,
                      text->bold,
                      text->italic,
                      text->underline);
        }
        if (text->pageBreak)
        {
            return;
        }

        drawGlyph(g,
                  text->font,
                  text->videoBuffer,
                  text->cursorX,
                  text->cursorY,
                  text->activeColor,
                  text->bold,
                  text->italic,
                  text->underline);
        if (text->underline)
        {
            underlineGap(text->cursorX + g.width,
                         text->cursorY + text->font->lineHeight - 2,
                         text->letterSpacing,
                         text->videoBuffer,
                         text->activeColor);
        }
        text->cursorX += g.width + text->letterSpacing;
    }
}

Text TextSystem::makeText(const std::string& text,
                          Font* font,
                          uint16_t* videoBuffer,
                          int startX,
                          int startY,
                          int color,
                          int letterSpacing,
                          int lineSpacing,
                          int spaceWidth,
                          int maxX,
                          int maxY)
{
    Text newText;
    newText.cursorX = startX;
    newText.cursorY = startY;
    newText.startX = startX;
    newText.startY = startY;
    newText.content = text;
    newText.baseColor = color;
    newText.activeColor = color;
    newText.font = font;
    newText.videoBuffer = videoBuffer;
    newText.cursorPos = 0; // Start at the beginning of the text
    newText.counter = 0;
    newText.bold = false;
    newText.italic = false;
    newText.underline = false;
    newText.letterSpacing = letterSpacing;
    newText.lineSpacing = lineSpacing;
    newText.spaceWidth = spaceWidth;
    newText.maxX = maxX;
    newText.maxY = maxY;
    newText.pageBreak = false;
    return newText;
}

uint8_t TextSystem::getNextChar(Text* text)
{
    if (text->cursorPos + 1 < static_cast<int>(text->content.size()))
    {
        return static_cast<uint8_t>(text->content[++text->cursorPos]);
    }
    return 0xFEu; /// Return a special value indicating no more characters
}

AE_ITCM_CODE void TextSystem::drawPixel(uint16_t* videoBuffer, int x, int y, int paletteValue)
{
    int wordIndex = (y * 256 + x) / 2;
    uint16_t currentWord = videoBuffer[wordIndex];
    if (x % 2 == 0) //Clear the lower 8 bits, then inject our 8-bit color index
    {
        videoBuffer[wordIndex] = (currentWord & 0xFF00) | (paletteValue & 0xFF);
    }
    else //Clear the upper 8 bits, then inject our 8-bit color index shifted up
    {
        videoBuffer[wordIndex] = (currentWord & 0x00FF) | ((paletteValue & 0xFF) << 8);
    }
}

void TextSystem::underlineGap(int startX, int y, int width, uint16_t* videoBuffer, int color)
{
    for (int x = 0; x < width; x++)
    {
        int screenX = startX + x;
        if (screenX >= 0 && screenX < 256 && y >= 0 && y < 192)
        {
            drawPixel(videoBuffer, screenX, y, color);
        }
    }
}

void textSystemTickLayer(aegis::components::TextLayer& layer)
{
    if (layer.appearingText == nullptr)
    {
        return;
    }

    if (layer.appearingText->pageBreak)
    {
        return;
    }

    if (layer.appearingText->cursorPos < static_cast<int>(layer.appearingText->content.size()))
    {
        if (layer.appearingText->counter <= 0)
        {
            layer.ts.drawNextFromText(layer.appearingText.get());
            if (!layer.appearingText->pageBreak)
            {
                layer.appearingText->cursorPos++;
            }
            layer.appearingText->counter = layer.ts.APPEAR_DELAY;
        }
        else
        {
            layer.appearingText->counter--;
        }
    }
    else
    {
        layer.appearingText.reset();
    }
}

namespace aegis::text
{

void configure(aegis::components::TextLayer& layer, const TextConfig& config, bool loadDefaultPalette)
{
    layer.active = true;
    layer.font.reset();

    if (config.videoBuffer != nullptr)
    {
        layer.videoBuffer = config.videoBuffer;
    }

    if (config.fontNamePath != nullptr)
    {
        layer.font = aegis::text::loadFont(*config.fontNamePath, config.fontSize);
        layer.fontSize = config.fontSize;
        layer.letterSpacing = std::max(1, layer.fontSize / 12);
        layer.lineSpacing = std::max(1, layer.fontSize / 6);
        layer.spaceWidth = std::max(1, layer.fontSize / 6);
    }
    else if (config.fontPalettePath != nullptr)
    {
        aegis::text::loadPalette(*config.fontPalettePath, config.isSub);
    }

    if (loadDefaultPalette)
    {
        if (layer.font == nullptr)
        {
            logMessage(LogSeverity::WARNING, "Cannot load a font palette if a font has not been loaded first!");
        }
        else
        {
            aegis::text::loadDefaultPalette();
        }
    }
}

void reset(aegis::components::TextLayer& layer)
{
    layer.active = false;
    appearTextStop(layer);
    layer.font.reset();
}

void update(aegis::components::TextLayer& layer, ae::q20_12_t /*dt*/)
{
    textSystemTickLayer(layer);
}

void drawText(
    aegis::components::TextLayer& layer, const std::string& text, int x, int y, TextColor color, int xBoundary)
{
    if (!layer.font || !layer.videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called without font or videoBuffer");
        return;
    }
    layer.ts.drawText(text,
                      layer.font.get(),
                      layer.videoBuffer,
                      x,
                      y,
                      static_cast<int>(color),
                      layer.letterSpacing,
                      layer.lineSpacing,
                      layer.spaceWidth,
                      xBoundary);
}

void appearText(aegis::components::TextLayer& layer,
                const std::string& text,
                int x,
                int y,
                TextColor color,
                int maxX,
                int maxY,
                bool hyphenate)
{
    if (!layer.font || !layer.videoBuffer)
    {
        logMessage(LogSeverity::WARNING, "Called without font or videoBuffer");
        return;
    }
    layer.ts.appearText(layer.appearingText,
                        text,
                        layer.font.get(),
                        layer.videoBuffer,
                        x,
                        y,
                        static_cast<int>(color),
                        layer.letterSpacing,
                        layer.lineSpacing,
                        layer.spaceWidth,
                        maxX,
                        maxY,
                        hyphenate);
}

void appearTextSkip(aegis::components::TextLayer& layer)
{
    layer.ts.appearTextSkip(layer.appearingText.get());
}

bool appearTextPaused(const aegis::components::TextLayer& layer)
{
    return layer.ts.appearTextPaused(layer.appearingText.get());
}

void appearTextNextPage(aegis::components::TextLayer& layer)
{
    layer.ts.appearTextNextPage(layer.appearingText.get());
}

void appearTextStop(aegis::components::TextLayer& layer)
{
    layer.appearingText.reset();
}

bool appearTextDone(const aegis::components::TextLayer& layer)
{
    return layer.ts.appearTextDone(layer.appearingText.get());
}

void drawGlyph(aegis::components::TextLayer& layer,
               const Glyph& glyph,
               int x,
               int y,
               int color,
               bool bold,
               bool italic,
               bool underline)
{
    layer.ts.drawGlyph(glyph, layer.font.get(), layer.videoBuffer, x, y, color, bold, italic, underline);
}

const Glyph* getGlyph(const aegis::components::TextLayer& layer, char c, bool bold)
{
    if (layer.font == nullptr)
    {
        return nullptr;
    }
    if (bold)
    {
        return &layer.font->boldGlyphs[static_cast<unsigned char>(c)];
    }
    return &layer.font->glyphs[static_cast<unsigned char>(c)];
}

void clearArea(aegis::components::TextLayer& layer, int x, int y, int width, int height)
{
    layer.ts.clearArea(layer.videoBuffer, x, y, width, height);
}

void clearScreen(aegis::components::TextLayer& layer)
{
    aegis::text::clearScreen(layer.videoBuffer);
    appearTextStop(layer);
}

} // namespace aegis::text

void textSystem(entt::registry& registry, ae::q20_12_t dt)
{
    for (auto [entity, text] : registry.view<aegis::components::TextLayer>().each())
    {
        (void)entity;
        if (text.active)
        {
            aegis::text::update(text, dt);
        }
    }
}
