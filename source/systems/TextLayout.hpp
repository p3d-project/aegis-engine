/**
 * @file TextLayout.hpp
 * @brief Provides text layout utilities for measuring and positioning text.
 *
 * Contains functions for applying text styles, measuring word widths, handling line breaks,
 * and determining when pages are full or words should wrap.
 *
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include "types/TextTypes.hpp"

namespace TextLayout
{
/**
 * @brief Updates bold, italic, and underline flags from an embedded style instruction byte.
 *
 * @param font       Active font (checked for boldLoaded before enabling bold).
 * @param flags      Bitmask of TextInstruction style flags or TextInstruction::RESET.
 * @param bold       Output bold state.
 * @param italic     Output italic state.
 * @param underline  Output underline state.
 */
inline void applyStyle(Font& font, unsigned char flags, bool& bold, bool& italic, bool& underline)
{
    const bool isReset = (flags == static_cast<unsigned char>(TextInstruction::RESET));
    bold = !isReset && ((flags & static_cast<unsigned char>(TextInstruction::STYLE_BOLD)) != 0) && font.boldLoaded;
    italic = !isReset && ((flags & static_cast<unsigned char>(TextInstruction::STYLE_ITALIC)) != 0);
    underline = !isReset && ((flags & static_cast<unsigned char>(TextInstruction::STYLE_UNDERLINE)) != 0);
}

/**
 * @brief Measures the visible pixel width of the word starting at @p position.
 *
 * Excludes trailing letter spacing and embedded formatting instruction bytes.
 *
 * @param text      Active text state containing content, font, and spacing settings.
 * @param position  Byte index into @p text.content where the word begins.
 * @return Visible pixel width of the word.
 */
inline int wordWidth(const Text& text, std::size_t position)
{
    bool bold = text.bold;
    bool italic = text.italic;
    bool underline = text.underline;
    int advance = 0;
    int width = 0;
    while (position < text.content.size())
    {
        const auto c = static_cast<unsigned char>(text.content[position++]);
        if (c == ' ' || c == '\n')
        {
            break;
        }
        if (c == TextInstructionMarker)
        {
            if (position + 1 >= text.content.size())
            {
                break;
            }
            const auto instruction = static_cast<unsigned char>(text.content[position++]);
            const auto argument = static_cast<unsigned char>(text.content[position++]);
            if (instruction == static_cast<unsigned char>(TextInstruction::STYLE_CHANGE))
            {
                applyStyle(*text.font, argument, bold, italic, underline);
            }
            continue;
        }
        const Glyph& glyph = bold ? text.font->boldGlyphs[c] : text.font->glyphs[c];
        if (glyph.width == 0)
        {
            advance += text.spaceWidth;
            width = advance;
        }
        else
        {
            const int slant = italic ? ((glyph.height - 1) * 64) >> 8 : 0;
            width = advance + glyph.width + slant;
            advance += glyph.width + text.letterSpacing;
        }
    }
    return width;
}

/**
 * @brief Advances the text cursor to the start of the next line.
 *
 * @param text  Active text state to update.
 */
inline void newLine(Text& text)
{
    text.cursorX = text.startX;
    text.cursorY += text.font->lineHeight + text.lineSpacing;
}

/**
 * @brief Checks whether the next line would overflow @p text.maxY and sets @p text.pageBreak.
 *
 * @param text  Active text state to inspect and update.
 * @return true if pagination is enabled and the current page is full.
 */
inline bool pageFull(Text& text)
{
    text.pageBreak = text.maxY > 0 && text.cursorY + text.font->lineHeight > text.maxY;
    return text.pageBreak;
}

/**
 * @brief Determines whether the next word after a space should wrap onto a new line.
 *
 * @param text  Active text state positioned at a space character.
 * @return true if the following word exceeds @p text.maxX.
 */
inline bool shouldWrapWord(const Text& text)
{
    return text.cursorX + text.spaceWidth + wordWidth(text, text.cursorPos + 1) > text.maxX;
}

/**
 * @brief Prepares the cursor before drawing a glyph, breaking overlong words when hyphenation is enabled.
 *
 * Performs a visual character-based break (not linguistic hyphenation) and advances to a new line
 * when the current glyph or remaining word would overflow @p text.maxX.
 *
 * @param text   Active text state to inspect and update.
 * @param glyph  Glyph about to be drawn.
 * @return true if the caller should draw a hyphen at the previous cursor position.
 */
inline bool prepareGlyph(Text& text, const Glyph& glyph)
{
    // Leave ordinary text wrapping and pagination to their existing paths.
    if (!text.hyphenate || pageFull(text))
    {
        return false;
    }

    const Glyph& hyphen = text.bold ? text.font->boldGlyphs['-'] : text.font->glyphs['-'];
    const int slant = text.italic ? ((hyphen.height - 1) * 64) >> 8 : 0;
    const int hyphenWidth = hyphen.width > 0 ? hyphen.width + slant : 0;
    const int remaining = wordWidth(text, text.cursorPos);
    const bool wordOverflows = text.cursorX + remaining > text.maxX;
    const int glyphSlant = text.italic ? ((glyph.height - 1) * 64) >> 8 : 0;
    const bool glyphOverflows = text.cursorX + glyph.width + glyphSlant > text.maxX;
    // Reserve room for a hyphen only when this break actually splits an overlong word.
    const bool needsHyphenSpace =
        hyphen.width > 0 && wordOverflows && text.cursorX + glyph.width + text.letterSpacing + hyphenWidth > text.maxX;
    if (text.cursorX > text.startX && (glyphOverflows || needsHyphenSpace))
    {
        const bool drawHyphen = hyphen.width > 0 && text.cursorX + hyphenWidth <= text.maxX;
        // Keep cursorPos unchanged so the caller retries this glyph on the new line/page.
        newLine(text);
        pageFull(text);
        return drawHyphen;
    }
    return false;
}
} // namespace TextLayout
