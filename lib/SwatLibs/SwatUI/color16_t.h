#pragma once
#include <Config_App.h>
#include <stdint.h>

struct color16_t {
  uint16_t value;

  // Constructor and operator for implicit <->uint16_t conversion
  color16_t(uint16_t v = 0) : value(v) {}
  operator uint16_t() const { return value; }

  // Component getters / setters
  uint8_t r() const { return (value >> 11) & 0x1F; }

  // Static color definitions
  static const uint16_t Red = 0xF800;
  static const uint16_t Blue = 0x001F;

  // Helper methods
  static color16_t fromRGB(uint8_t r, uint8_t g, uint8_t b) {
    return color16_t(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
  }
};