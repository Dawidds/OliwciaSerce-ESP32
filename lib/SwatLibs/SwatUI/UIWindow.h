#pragma once
#include <Config_All.h>


class UIWindow {
  int16_t  width;
  int16_t  height;
  uint16_t bgColor = TFT_BLACK;

public:
  UIWindow(int16_t w, int16_t h) : width(w), height(h) {
  }
  int16_t getWidth() const {
    return width;
  }
  int16_t getHeight() const {
    return height;
  }

  void drawDiff() {
  }

  void redraw() {
  }
};