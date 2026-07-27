#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectSolid : public Effect {
public:
  uint8_t colorR = 255;
  uint8_t colorG = 190;
  uint8_t colorB = 70;

  const char* getName() override {
    return "solid";
  }
  const char* getDescription() override {
    return "Solid color effect";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.r", &colorR, "Solid color R", "solid_r", 0, 255);
    console.addVar("fx.g", &colorG, "Solid color G", "solid_g", 0, 255);
    console.addVar("fx.b", &colorB, "Solid color B", "solid_b", 0, 255);
  }

  void update(LedLayer& layer) override {
    int  len = layer.size();
    CRGB rgb(colorR, colorG, colorB);
    for (int i = 0; i < len; i++) {
      layer.setPixel(i, CRGB16(rgb));
    }
  }
};
