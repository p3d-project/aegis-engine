/**
 * @file TextSystem.hpp
 * @brief Manages rendering text from a bitmap.
 * @author Gregory Munroo (ggmini)
 */

#pragma once

#include "types/TextTypes.hpp"
#include "types/Types.hpp"
#include "utils/TextUtils.hpp"
#include <entt/entt.hpp>
#include <memory>
#include <string>

class TextSystem
{
  public:
    /**
     * @brief Draw text to the screen.
     * @param text The text to draw.
     * @param font Pointer to the font to use for rendering.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param x The x-coordinate to start drawing the text.
     * @param y The y-coordinate to start drawing the text.
     * @param color The color to use for the text.
     * @param letterSpacing Pixels of horizontal space to add after each glyph.
     * @param lineSpacing Pixels of vertical space to add after each line, on top of the font's line height.
     * @param spaceWidth Pixels of horizontal space a ' ' character takes up.
     * @param xBoundary Right edge (exclusive) used for word wrapping.
     */
    void drawText(const std::string& text,
                  Font* font,
                  uint16_t* videoBuffer,
                  int x,
                  int y,
                  int color,
                  int letterSpacing,
                  int lineSpacing,
                  int spaceWidth,
                  int xBoundary);

    /**
     * @brief Create a Text object and renders each character with a delay to simulate typing effect.
     * @param appearingText The current apperance of the text
     * @param text The text to render.
     * @param font Pointer to the font to use for rendering.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param x The x-coordinate to start drawing the text.
     * @param y The y-coordinate to start drawing the text.
     * @param color The color to use for the text.
     * @param letterSpacing Pixels of horizontal space to add after each glyph.
     * @param lineSpacing Pixels of vertical space to add after each line, on top of the font's line height.
     * @param spaceWidth Pixels of horizontal space a ' ' character takes up.
     * @param maxX Right edge (exclusive) used for word wrapping.
     * @param maxY Bottom edge of the text area. When a line would not fit above it, the text pauses until
     *             appearTextNextPage() is called. 0 disables pagination.
     * @param hyphenate Enable character-based splitting of overlong words (dialogue only).
     */
    void appearText(std::unique_ptr<Text>& appearingText,
                    const std::string& text,
                    Font* font,
                    uint16_t* videoBuffer,
                    int x,
                    int y,
                    int color,
                    int letterSpacing,
                    int lineSpacing,
                    int spaceWidth,
                    int maxX = 256,
                    int maxY = 0,
                    bool hyphenate = false);

    /**
     * @brief If a text is currently being rendered with appearText, this function will immediately render the rest of the text without delay.
     * @note Stops at the end of the current page if the text is paginated.
     * @param appearingText The current apperance of the text
     */
    void appearTextSkip(Text* appearingText);

    /**
     * @brief Check if the text being rendered with appearText is waiting for the next page.
     * @param appearingText The current apperance of the text
     * @return true if the current page is full and more text remains, false otherwise.
     */
    bool appearTextPaused(const Text* appearingText) const;

    /**
     * @brief Clear the text area and continue the paused text from the top of it.
     * @param appearingText The current apperance of the text
     */
    void appearTextNextPage(Text* appearingText);

    /**
     * @brief Check if the text being rendered with appearText has finished appearing.
     * @param appearingText The current apperance of the text
     * @return true if the text has finished appearing, false otherwise.
     */
    bool appearTextDone(const Text* appearingText) const;

    /**
     * @brief Draw a single glyph to the screen.
     * @param glyph The glyph to draw.
     * @param font Pointer to the font that contains the glyph.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param x The x-coordinate to start drawing the glyph.
     * @param y The y-coordinate to start drawing the glyph.
     * @param color The color to use for the glyph.
     * @param bold Whether to use the bold version of the bitmap.
     * @param italic Whether the glyph should be sheared to simulate italic text.
     * @param underline Whether the glyph should be underlined.
     */
    void drawGlyph(const Glyph& glyph,
                   Font* font,
                   uint16_t* videoBuffer,
                   int x,
                   int y,
                   int color,
                   bool bold,
                   bool italic,
                   bool underline);

    /**
      * @brief Clear a rectangular area of the text video buffer.
      * @param videoBuffer Pointer to the video buffer to clear.
      * @param x The x-coordinate of the top-left corner of the area to clear.
      * @param y The y-coordinate of the top-left corner of the area to clear.
      * @param width The width of the area to clear.
      * @param height The height of the area to clear.
      */
    void clearArea(uint16_t* videoBuffer, int x, int y, int width, int height);

  private:
    friend void textSystemTickState(struct TextRuntimeState& state);

    int APPEAR_DELAY = 2;
    /// 128 = 1 pixel shift every 2 rows, 64 = 1 pixel shift every 4 rows
    int SLANT_FACTOR = 64;

    /**
     * @brief Draw the next character from the text struct to the screen.
     * @note Used to draw text which appears character by character.
     */
    void drawNextFromText(Text* text);

    /**
     * @brief Initialize a stack-allocated Text state object.
     * @param text The text content for the Text object.
     * @param font Pointer to the font to use for rendering the text.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param startX The x-coordinate to start drawing the text.
     * @param startY The y-coordinate to start drawing the text.
     * @param color The color to use for the text.
     * @param letterSpacing Pixels of horizontal space to add after each glyph.
     * @param lineSpacing Pixels of vertical space to add after each line, on top of the font's line height.
     * @param spaceWidth Pixels of horizontal space a ' ' character takes up.
     * @param maxX Right edge (exclusive) used for word wrapping.
     * @param maxY Bottom edge used for pagination. 0 disables pagination.
     * @return Value-initialized Text object.
     */
    static Text makeText(const std::string& text,
                         Font* font,
                         uint16_t* videoBuffer,
                         int startX,
                         int startY,
                         int color,
                         int letterSpacing,
                         int lineSpacing,
                         int spaceWidth,
                         int maxX = 256,
                         int maxY = 0);

    /**
     * @brief Get the next byte from a given Text object.
     * @param text Pointer to the Text object to extract the next byte from.
     * @return The next byte in the Text object's content, or 0xFE if there are no more bytes.
     * @note This function automatically increments the cursor position in the Text object.
     */
    uint8_t getNextChar(Text* text);

    /**
     * @brief Draw a single pixel to the video buffer.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param x The x-coordinate of the pixel to draw.
     * @param y The y-coordinate of the pixel to draw.
     * @param paletteValue The color index in the palette to use for the pixel.
     */
    void drawPixel(uint16_t* videoBuffer, int x, int y, int paletteValue);

    /**
     * @brief Underline a specificed area.
     * @param startX The starting x-coordinate of the area to underline.
     * @param y The y-coordinate of the area to underline.
     * @param width The width of the area to underline.
     * @param videoBuffer Pointer to the video buffer to draw to.
     * @param color The color to use for the underline.
     * @details This function draws a horizontal line of the specified width at the specified y-coordinate, starting from the specified x-coordinate.
     * It should be used to underline gaps in the text, that are not handled by the regular text rendering, i.e. the gaps between letters or spaces.
     */
    void underlineGap(int startX, int y, int width, uint16_t* videoBuffer, int color);
};

/**
 * @brief Non-serializable per-entity text runtime state attached alongside FlatBuffers Components::Text.
 */
struct TextRuntimeState
{
    bool active = false;
    TextSystem ts{};
    std::unique_ptr<Text> appearingText;
    std::unique_ptr<Font> font;
    uint16_t* videoBuffer = nullptr;
    int fontSize = 0;
    int letterSpacing = 1;
    int lineSpacing = 2;
    int spaceWidth = 2;
};

namespace aegis::text
{

/**
 * @brief Configures font, video buffer, and palette on a TextRuntimeState.
 */
void configure(TextRuntimeState& state, const TextConfig& config, bool loadDefaultPalette = true);

/**
 * @brief Deactivates a TextRuntimeState and releases its appearing text and font.
 */
void reset(TextRuntimeState& state);

/**
 * @brief Advances typewriter text appearance by one frame.
 */
void update(TextRuntimeState& state, ae::q20_12_t dt);

/**
 * @brief Draws static wrapped text immediately to the configured video buffer.
 */
void drawText(TextRuntimeState& state,
              const std::string& text,
              int x,
              int y,
              TextColor color = TextColor::WHITE,
              int xBoundary = 256);

/**
 * @brief Starts typewriter text rendering with optional pagination and hyphenation.
 */
void appearText(TextRuntimeState& state,
                const std::string& text,
                int x,
                int y,
                TextColor color = TextColor::WHITE,
                int maxX = 256,
                int maxY = 0,
                bool hyphenate = false);

/**
 * @brief Immediately draws the rest of the current page of appearing text.
 */
void appearTextSkip(TextRuntimeState& state);

/**
 * @brief Returns true if paginated appearing text is paused awaiting next page.
 */
bool appearTextPaused(const TextRuntimeState& state);

/**
 * @brief Clears the text area and resumes paused paginated text from the top.
 */
void appearTextNextPage(TextRuntimeState& state);

/**
 * @brief Stops active typewriter text and clears its state.
 */
void appearTextStop(TextRuntimeState& state);

/**
 * @brief Returns true if appearing text has finished or none is active.
 */
bool appearTextDone(const TextRuntimeState& state);

/**
 * @brief Draws a single glyph directly into the configured video buffer.
 */
void drawGlyph(TextRuntimeState& state,
               const Glyph& glyph,
               int x,
               int y,
               int color,
               bool bold = false,
               bool italic = false,
               bool underline = false);

/**
 * @brief Returns the glyph entry for a character in the loaded font, or nullptr if no font is loaded.
 */
const Glyph* getGlyph(const TextRuntimeState& state, char c, bool bold = false);

/**
 * @brief Clears a rectangular region of the text video buffer.
 */
void clearArea(TextRuntimeState& state, int x, int y, int width, int height);

/**
 * @brief Clears the entire text video buffer and stops any active typewriter text.
 */
void clearScreen(TextRuntimeState& state);

} // namespace aegis::text

/**
 * @brief ECS system that advances all active TextRuntimeState typewriter animations.
 */
void textSystem(entt::registry& registry, ae::q20_12_t dt);
