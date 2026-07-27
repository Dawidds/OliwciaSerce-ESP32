#pragma once
#include <Config_App.h>
// #include "Config_Defs.h"
#include <Config_LGFX.hpp>
// #include "Config_Vars.h"
#include "../UIElement.h"
#include "Macros.h"
#include <Arduino.h>
extern LGFX tft;

// TODO: Move those debug globals somewhere. And ofc not fully working yet
static uint8_t debugUiLabelLetterBorderEnabled = 0; // 0: disabled, 1: enabled only update, 2: enabled always

#define CFG_debugUiLabelLetterBorder TFT_RED
#define CFG_debugUiLabelLetterBorderUpdated TFT_GREEN
#define CFG_debugUiLabelLetterBorderOffset 0 // [px] how much bounding box will be larger than its actual size

template <size_t BufferLength> class Label : public UIElement {
  char text[BufferLength];
  bool partialUpdatesEnabled = true; // TODO: move to template
  bool clipDrawtoHeight      = true;

  uint8_t updated = 1;
  bool    textMask[BufferLength];       // TODO: mask max character - for larger buffers
  int32_t fontCharacterWidthOffset = 0; // this will be added to character width
  // int32_t fontHeightClipOffset = 0; // TODO
  // int32_t fontHeightClipOffsetBottom = 0;
  int32_t textMaskFirstDotPos =
    BufferLength; // TOTO: make it optional. now if position of dot changed we redraw rest of mask
  // TODO: void predraw() / setText can already prepare list of letters and positions to draw

  // TODO: mask should be logic ANDed every setText call, so it should rather be called freshMask
  // TODO: FontHelper? can for example draw

public:
  uint16_t color = TFT_WHITE;
  using UIElement::bgColor;
  const lgfx::v1::IFont* font = &fonts::FreeSans18pt7b;

  int32_t debugUiLabelSimulateSlowDrawing = 0;

  Label(int32_t x = 0, int32_t y = 0) {
    this->x       = x;
    this->y       = y;
    this->text[0] = '\0';
    this->setDirty();
  }

  Label(const char* initText, uint16_t color = TFT_WHITE, int16_t bgColor = TFT_BLACK, int32_t x = 0, int32_t y = 0) {
    this->setText(initText);
    this->x       = x;
    this->y       = y;
    this->color   = color;
    this->bgColor = bgColor;
    this->setDirty();
  }

  size_t getBufferLength() const {
    return BufferLength;
  }

  void setFont(const lgfx::v1::IFont* font, bool updateBboxHeight = true) {
    if (this->font != font) {
      this->font    = font;
      this->updated = 1;
    }
  }

  void setFontCharacterWidthOffset(int32_t offset) {
    if (this->fontCharacterWidthOffset != offset) {
      this->fontCharacterWidthOffset = offset;
      this->updated                  = 1;
    }
  }

  void setText(const char* text, bool forceFullRedraw = false) {
    // Label text unchanged
    if (strcmp(this->text, text) == 0 && !forceFullRedraw) {
      return;
    }
    this->updated = 1;

    // Full updates - just copy buffer
    if (false == partialUpdatesEnabled) {
      strncpy(this->text, text, BufferLength - 1);
      this->text[BufferLength - 1] = '\0';
      return;
    }

    // Partial updates enabled
    // Check if dot position chnanged
    size_t newDotPos = 0;
    while (text[newDotPos] && newDotPos < BufferLength) {
      if (text[newDotPos] == '.') break;
      newDotPos++;
    }
    if (newDotPos != textMaskFirstDotPos) {
      this->textMaskFirstDotPos = newDotPos;
    }
    else
      newDotPos = BufferLength; // "imagine that no dot in the text", so following algorithm will work as usual

    // Prepare change mask
    size_t len = 0;
    while (text[len] && len < BufferLength) {
      this->textMask[len] = (len >= newDotPos) | forceFullRedraw | (this->text[len] != text[len]);
      this->text[len]     = text[len];
      len++;
    }
    while (len < BufferLength) { // Fill rest with zeros
      this->textMask[len] = 1;
      this->text[len++]   = '\0';
    }
  }

  void setColor(uint16_t color, uint16_t bgColor) {
    if (this->color != color || this->bgColor != bgColor) {
      this->color                 = color;
      this->debugDrawOutlineColor = color;
      this->bgColor               = bgColor;
      this->setDirty();
    }
  }

  inline void enablePartialUpdates(bool enabled = true) {
    this->partialUpdatesEnabled = enabled;
  }

  void clear() override {
    UIElement::clear();
  }

  void draw() override {
    // Common code
    if (!visible) return; // TODO: erase old?
    if (!updated) return;
    if (!text[0]) return;
    updated = 0;

    tft.setFont(font);
    tft.setTextColor(color, bgColor);
    tft.setTextDatum(lgfx::v1::textdatum_t::top_left);

    if (clipDrawtoHeight) tft.setClipRect(x, y, w + 999, h);

    // Partial or full redraw
    if (partialUpdatesEnabled) {
      drawPartialUpdate();
    }
    else { // Normal, full redraw
      int16_t newW = tft.drawString(text, x, y);
      // setSize(newW, tft.fontHeight());
      setSize(newW, h);
    }

    if (clipDrawtoHeight) tft.clearClipRect();

    dirty = 0;
  }

private:
  void drawPartialUpdate() {
    lgfx::v1::FontMetrics metrics;
    lgfx::v1::TextStyle   style = tft.getTextStyle();
    font->getDefaultMetric(&metrics);

    // In the future maybe support datums, right now fuck it
    // int32_t sx = 65536 * 1;
    // int32_t sy = 65536 * 1;
    // // int32_t cwidth = text_width(string, font, &metrics); // Find the pixel width of the string in the font
    // int32_t cheight = (metrics.height * sy) >> 16;
    // int32_t left = 0;
    // int32_t right = 0;

    int32_t startX   = x;
    int32_t startY   = y + metrics.baseline;
    int16_t sumX     = 0;
    size_t  pos      = 0;
    int32_t filled_x = 0;
    // SerialPrintSafe("Drawing |%s| at x=%d,y=%d (startX=%d,startY=%d)\n", text, x, y, startX, startY);
    // SerialPrintSafe("w=%d, h=%d\n", w, h);
    // SerialPrintSafe("metrics.baseline=%d, metrics.height=%d\n", metrics.baseline, metrics.height);
    while (text[pos] && pos < BufferLength) {
      uint16_t uniCode = (uint16_t)text[pos];
      font->updateFontMetric(&metrics, uniCode);

      // Apply font size customization
      metrics.x_advance += this->fontCharacterWidthOffset;

      // // Nice calculations, although uneccessary xd
      // int32_t sxoffset = (metrics.x_offset * sx) >> 16;
      // if (left == 0 && right == 0 && metrics.x_offset < 0) left = right = - sxoffset;
      // int32_t sxadvance = (metrics.x_advance * sx) >> 16;
      // right = left + std::max<int>(sxadvance, ((metrics.width * sx) >> 16) + sxoffset);
      // right = left + (int)(std::max<int>(metrics.x_advance, metrics.width + metrics.x_offset) * sx);
      // left += sxadvance;
      // SerialPrintSafe("  '%c'(mask:%d) || sumX=%d left=%d right=%d\n", text[pos], textMask[pos], sumX, left, right);
      // SerialPrintSafe("               || baseline=%d height=%d width=%d x_advance=%d y_advance=%d x_offset=%d
      // y_offset=%d\n",
      //     metrics.baseline, metrics.height, metrics.width, metrics.x_advance, metrics.y_advance, metrics.x_offset,
      //     metrics.y_offset);

      // Draw letter if changed
      if (dirty || textMask[pos]) {
        font->drawChar(&tft, startX + sumX, startY, uniCode, &style, &metrics, filled_x);
        sumX += metrics.x_advance;

        if (debugUiLabelLetterBorderEnabled == 2) { // only updates
          int16_t letterX = startX + sumX - metrics.x_advance + metrics.x_offset;
          int16_t letterY = startY - metrics.baseline;
          int16_t letterW =
            (metrics.width > 0) ? metrics.width : metrics.x_advance; // if space or similar, just use x_advance
          int16_t letterH = metrics.height;
          tft.drawRect(letterX - CFG_debugUiLabelLetterBorderOffset, letterY - CFG_debugUiLabelLetterBorderOffset,
                       letterW + 2 * CFG_debugUiLabelLetterBorderOffset,
                       letterH + 2 * CFG_debugUiLabelLetterBorderOffset, CFG_debugUiLabelLetterBorderUpdated);
        }
      }
      else {
        sumX += metrics.x_advance;
        if (debugUiLabelLetterBorderEnabled >= 1) { // always (not only updates)
          int16_t letterX = startX + sumX - metrics.x_advance + metrics.x_offset;
          int16_t letterY = startY - metrics.baseline;
          int16_t letterW =
            (metrics.width > 0) ? metrics.width : metrics.x_advance; // if space or similar, just use x_advance
          int16_t letterH = metrics.height;
          tft.drawRect(letterX - CFG_debugUiLabelLetterBorderOffset, letterY - CFG_debugUiLabelLetterBorderOffset,
                       letterW + 2 * CFG_debugUiLabelLetterBorderOffset,
                       letterH + 2 * CFG_debugUiLabelLetterBorderOffset, CFG_debugUiLabelLetterBorder);
        }
      }

      pos++;
    }

    int16_t newW = sumX;
    // int16_t newH = metrics.height;
    int16_t newH = h;
    // Save bounding box for future use
    if (newW != this->w || newH != this->h) {
      // if (newW < this->w) { // clear missing old area at end
      //   tft.fillRect(startX + newW, startY - metrics.baseline, this->w - newW, metrics.height, bgColor);
      // }
      setSize(newW, newH); // update bbox but dont set dirty
    }
  }
};