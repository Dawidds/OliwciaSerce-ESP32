#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectSolidHsv : public Effect {
public:
  uint8_t hue = 0;
  uint8_t sat = 255;
  uint8_t val = 255;

  const char* getName() override {
    return "solidhsv";
  }
  const char* getDescription() override {
    return "Solid color (HSV)";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.hue", &hue, "HSV Hue", "solidhsv_hue", 0, 255);
    console.addVar("fx.sat", &sat, "HSV Saturation", "solidhsv_sat", 0, 255);
    console.addVar("fx.val", &val, "HSV Value", "solidhsv_val", 0, 255);
  }

  void update(LedLayer& layer) override {
    int  len = layer.size();
    CRGB rgb;
    hsv2rgb_rainbow(CHSV(hue, sat, val), rgb);
    for (int i = 0; i < len; i++) {
      layer.setPixel(i, CRGB16(rgb));
    }
  }
};
