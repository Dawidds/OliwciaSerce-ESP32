#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectSolidWhite : public Effect {
public:
  float   temperature = 1.0f;                       // 0 = pure yellow, 1 = pure white
  uint8_t colorR = 255, colorG = 255, colorB = 255; // multipliers

  const char* getName() override {
    return "solidwhite";
  }
  const char* getDescription() override {
    return "Solid white with temperature and RGB multipliers";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.temperature", &temperature, "White temperature (0-yellow, 1-white)", "solidwhite_temp", 0.0f,
                   1.0f);
    console.addVar("fx.color.r", &colorR, "White R multiplier", "solidwhite_r", 0, 255);
    console.addVar("fx.color.g", &colorG, "White G multiplier", "solidwhite_g", 0, 255);
    console.addVar("fx.color.b", &colorB, "White B multiplier", "solidwhite_b", 0, 255);
  }

  void update(LedLayer& layer) override {
    int len = layer.size();
    // Interpolate between yellow (255,255,0) and white (255,255,255)
    uint8_t baseR = 255;
    uint8_t baseG = 255;
    uint8_t baseB = (uint8_t)(255 * temperature);
    CRGB    base(baseR, baseG, baseB);
    CRGB    corrected((uint8_t)((base.r * colorR) / 255), (uint8_t)((base.g * colorG) / 255),
                      (uint8_t)((base.b * colorB) / 255));
    for (int i = 0; i < len; i++) {
      layer.setPixel(i, CRGB16(corrected));
    }
  }
};
