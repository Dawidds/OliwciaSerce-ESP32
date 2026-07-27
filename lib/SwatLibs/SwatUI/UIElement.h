#pragma once
#include "BoundingBox.h"
#include <Arduino.h>
#include <Config_App.h>
#include <Helpers.h>

#define UI_DIRTY_NONE 0
#define UI_DIRTY_FULL 1
#define UI_DIRTY_PARTIAL 2

class UIElement {
public:
  int16_t       x = 0, y = 0;
  int16_t       w = 0, h = 0;
  BoundingBox<> bbox;

  uint8_t  visible = 1;
  uint8_t  dirty   = 0; // "needs redraw" (eg. after being covered by popup)
  uint16_t bgColor = TFT_BLACK;

  // Debugs
  bool     debugDrawOutlineEnabled = false;
  uint16_t debugDrawOutlineColor   = TFT_RED;
  int8_t   debugDrawOutlineOffset  = 1; // [px] how much bounding box will be larger than its actual size

  UIElement(int16_t x = 0, int16_t y = 0, int16_t w = 0, int16_t h = 0) {
    this->x = x;
    this->y = y;
    this->w = w;
    this->h = h;
    updateBbox();
  }

  virtual void draw() = 0;

  virtual void redraw() {
    setDirty(UI_DIRTY_FULL);
    draw();
  }

  virtual void setDirty(int8_t dirty = UI_DIRTY_FULL) {
    this->dirty = dirty;
  }

  virtual void clear() {
    SerialPrintlnSafe("UIElement::clear() x=%d, y=%d, w=%d, h=%d, bbox.x=%d, bbox.y=%d, bbox.w=%d, bbox.h=%d", x, y, w,
                      h, bbox.x, bbox.y, bbox.width(), bbox.height());

    clearBboxWithBgColor();
  }

  void updateBbox() {
    this->bbox = BoundingBox<>::FromSize(x, y, x + w - 1, y + h - 1);
  }

  void setVisible(uint8_t visible = true, bool drawImmediately = false) {
    if (this->visible != visible) {
      this->visible = visible;
      this->dirty   = UI_DIRTY_FULL;
    }
    if (drawImmediately) {
      if (visible) {
        draw();
      }
      else {
        clear();
      }
    }
  }

  void setDimensions(int32_t x, int32_t y, int32_t w, int32_t h, bool updateBbox = true, bool clearShrinkedArea = true,
                     bool redraw = false) {
    if (this->x != x || this->y != y || this->w != w || this->h != h) {
      clearDebugOverlay();

      setPosition(x, y, false, false);
      setSize(w, h, updateBbox, clearShrinkedArea, redraw);

      drawDebugOverlay();
    }
  }

  void setPosition(int32_t x, int32_t y, bool updateBbox = true, bool redraw = false) {
    if (this->x != x || this->y != y) {
      clearDebugOverlay();

      this->x = x;
      this->y = y;
      if (updateBbox) {
        this->updateBbox();
      }
      if (redraw) {
        this->setDirty();
      }

      drawDebugOverlay();
    }
  }

  void setSize(int32_t newW, int32_t newH, bool updateBbox = true, bool clearShrinkedArea = true, bool redraw = false) {
    if (this->w != newW || this->h != newH) {
      clearDebugOverlay();

      // If size is reduced, clear the missing area
      if (clearShrinkedArea) {
        if (newW < this->w) {
          // log_d("Clearing shrinked area: x=%d, y=%d, w=%d, h=%d", x + newW, y, this->w - newW, this->h);
          tft.fillRect(x + newW, y, this->w - newW + 1, this->h, bgColor);
        }
        if (newH < this->h) {
          // log_d("Clearing shrinked area: x=%d, y=%d, w=%d, h=%d", x, y + newH, this->w, this->h - newH);
          tft.fillRect(x, y + newH, this->w + 1, this->h - newH, bgColor);
        }
      }
      this->w = newW;
      this->h = newH;

      if (updateBbox) {
        this->updateBbox();
      }
      if (redraw) {
        this->setDirty();
      }

      drawDebugOverlay();
    }
  }

  void clearBboxWithBgColor() {
    tft.fillRect(bbox.x, bbox.y, bbox.width(), bbox.height(), bgColor);
  }

  void clearDebugOverlay() {
    drawDebugOverlay(true);
  }
  void drawDebugOverlay(bool clear = false) {
    // Debug - outline
    if (debugDrawOutlineEnabled) {
      tft.drawRect(x - debugDrawOutlineOffset, y - debugDrawOutlineOffset, w + 2 * debugDrawOutlineOffset,
                   h + 2 * debugDrawOutlineOffset,
                   clear ? bgColor : debugDrawOutlineColor); // clean old
    }
  }
};