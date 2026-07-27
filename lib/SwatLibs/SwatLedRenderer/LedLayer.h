#pragma once
#include "CRGB16.h"
#include "Point2d16.h"
#include <Arduino.h>
#include <vector>

class LedLayer {
  private:
  std::vector<CRGB16> pixels;
  const std::vector<Point2d16> *map2D = nullptr;

  public:
  LedLayer(int numPixels);

  // -- Accessors --
  int size() const { return pixels.size(); }
  CRGB16 *getData() { return pixels.data(); }
  const CRGB16 *getData() const { return pixels.data(); }

  CRGB16 &operator[](int index);
  const CRGB16 &operator[](int index) const;

  // -- Drawing Primitives --
  void clear();
  void fill(const CRGB16 &color);
  void setPixel(int index, const CRGB16 &color);

  // -- Manipulation --
  void fadeToBlackBy(uint16_t amount);
  void downsample(int factor);
  void mirror(bool flipped = false);
  void flip(int startIndex = -1, int length = -1); // flip a segment, default whole layer

  // -- Blending --
  // Add colors from other layer (saturated addition)
  void add(const LedLayer &other);

  // Mix with other layer (ratio 0 = keep this, 255 = full other)
  void mix(const LedLayer &other, uint8_t ratio);

  // -- 2D Mapping --
  void set2dMap(const std::vector<Point2d16> *map);
  const Point2d16 *get2dPoint(int index) const;

  // -- Output Helpers --
  // Calculates the average color for a physical pixel (downsampling)
  // physicalIndex: index of the physical LED
  // factor: supersampling factor (e.g. 8 virtual pixels per 1 physical)
  CRGB16 getDownsampledPixel(int physicalIndex, int factore) const;
};
