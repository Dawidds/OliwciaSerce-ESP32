#pragma once
#include <stdint.h>

struct Point2d16 {
  int16_t x;
  int16_t y;

  Point2d16() : x(0), y(0) {}
  Point2d16(int16_t _x, int16_t _y) : x(_x), y(_y) {}
};