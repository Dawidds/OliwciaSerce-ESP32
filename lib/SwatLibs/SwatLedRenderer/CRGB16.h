#pragma once
#include <Arduino.h>
#include <FastLED.h>

struct CRGB16 {
  uint16_t r;
  uint16_t g;
  uint16_t b;

  CRGB16() : r(0), g(0), b(0) {}
  CRGB16(uint16_t _r, uint16_t _g, uint16_t _b) : r(_r), g(_g), b(_b) {}

  // Convert from 8-bit CRGB (scales up to 16-bit)
  CRGB16(const CRGB& c) {
    r = (uint16_t)c.r * 257;  // 255 * 257 = 65535
    g = (uint16_t)c.g * 257;
    b = (uint16_t)c.b * 257;
  }

  // Add
  CRGB16& operator+=(const CRGB16& rhs) {
    r += rhs.r;
    g += rhs.g;
    b += rhs.b;
    return *this;
  }

  // Divide (for averaging)
  CRGB16 operator/(uint8_t div) const { return CRGB16(r / div, g / div, b / div); }
};
