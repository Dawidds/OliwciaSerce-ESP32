#include "LedLayer.h"
#include <SerialHelper.h>

LedLayer::LedLayer(int numPixels) {
  pixels.resize(numPixels, CRGB16(0, 0, 0));
}

CRGB16 &LedLayer::operator[](int index) {
  if (index < 0 || index >= pixels.size()) {
    static CRGB16 dummy(0, 0, 0);
    return dummy;
  }
  return pixels[index];
}

const CRGB16 &LedLayer::operator[](int index) const {
  if (index < 0 || index >= pixels.size()) {
    static CRGB16 dummy(0, 0, 0);
    return dummy;
  }
  return pixels[index];
}

void LedLayer::clear() {
  for (auto &p : pixels) {
    p = CRGB16(0, 0, 0);
  }
}

void LedLayer::fill(const CRGB16 &color) {
  for (auto &p : pixels) {
    p = color;
  }
}

void LedLayer::setPixel(int index, const CRGB16 &color) {
  if (index >= 0 && index < pixels.size()) {
    pixels[index] = color;
  }
}

void LedLayer::fadeToBlackBy(uint16_t amount) {
  if (amount == 0)
    return;
  uint32_t scale = 65535 - amount;
  for (auto &p : pixels) {
    p.r = ((uint32_t)p.r * scale) >> 16;
    p.g = ((uint32_t)p.g * scale) >> 16;
    p.b = ((uint32_t)p.b * scale) >> 16;
  }
}

void LedLayer::downsample(int factor) {
  if (factor <= 1) return;
  uint32_t newSize = pixels.size() / factor;

  for (int i = 0; i < newSize; i++) {
    uint32_t sumR = 0, sumG = 0, sumB = 0;
    for (int j = 0; j < factor; j++) {
      int idx = i * factor + j;
      if (idx < pixels.size()) {
        sumR += pixels[idx].r;
        sumG += pixels[idx].g;
        sumB += pixels[idx].b;
      }
    }
    pixels[i] = CRGB16(sumR / factor, sumG / factor, sumB / factor);
  }
  // TODO: Optionally we could resize the vector, but dont need this yet
  // pixels.resize(newSize);
}

void LedLayer::mirror(bool flipped) {
  int len = pixels.size();
  for (int i = 0; i < len / 2; i++) {
    if (flipped) {
      pixels[len - 1 - i] = pixels[(len / 2) - i - 1];
    } else {
      pixels[len - 1 - i] = pixels[i];
    }
  }
}

void LedLayer::flip(int startIndex, int length) {
  // Ensure input sanity
  if (startIndex < 0) startIndex = 0;
  if (length < 0) length = pixels.size() - startIndex;
  int endIndex = startIndex + length - 1;
  if (endIndex >= pixels.size()) endIndex = pixels.size() - 1;

  while (startIndex < endIndex) {
    std::swap(pixels[startIndex], pixels[endIndex]);
    startIndex++;
    endIndex--;
  }
}

void LedLayer::add(const LedLayer &other) {
  int len = min(pixels.size(), other.pixels.size());
  for (int i = 0; i < len; i++) {
    uint32_t r = (uint32_t)pixels[i].r + other.pixels[i].r;
    uint32_t g = (uint32_t)pixels[i].g + other.pixels[i].g;
    uint32_t b = (uint32_t)pixels[i].b + other.pixels[i].b;

    pixels[i].r = (r > 65535) ? 65535 : r;
    pixels[i].g = (g > 65535) ? 65535 : g;
    pixels[i].b = (b > 65535) ? 65535 : b;
  }
}

void LedLayer::mix(const LedLayer &other, uint8_t ratio) {
  int len = min(pixels.size(), other.pixels.size());
  uint32_t ratioOther = ratio;
  uint32_t ratioThis = 255 - ratio;

  for (int i = 0; i < len; i++) {
    pixels[i].r = (pixels[i].r * ratioThis + other.pixels[i].r * ratioOther) >> 8;
    pixels[i].g = (pixels[i].g * ratioThis + other.pixels[i].g * ratioOther) >> 8;
    pixels[i].b = (pixels[i].b * ratioThis + other.pixels[i].b * ratioOther) >> 8;
  }
}

void LedLayer::set2dMap(const std::vector<Point2d16> *map) {
  map2D = map;
}

const Point2d16 *LedLayer::get2dPoint(int index) const {
  if (map2D && index >= 0 && index < map2D->size()) {
    return &(*map2D)[index];
  }
  return nullptr;
}

CRGB16 LedLayer::getDownsampledPixel(int physicalIndex, int factor) const {
  if (factor <= 0)
    return CRGB16(0, 0, 0);

  uint32_t physicalSize = pixels.size() / factor;

  int startVirtual = physicalIndex * factor;
  if (startVirtual >= pixels.size())
    return CRGB16(0, 0, 0);

  uint32_t sumR = 0, sumG = 0, sumB = 0;
  int count = 0;

  for (int j = 0; j < factor; j++) {
    int vIdx = startVirtual + j;
    if (vIdx < pixels.size()) {
      const CRGB16 &p = pixels[vIdx];
      sumR += p.r;
      sumG += p.g;
      sumB += p.b;
      count++;
    }
  }

  if (count == 0)
    return CRGB16(0, 0, 0);

  return CRGB16(sumR / count, sumG / count, sumB / count);
}
