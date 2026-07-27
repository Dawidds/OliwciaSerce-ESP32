#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectSolidPulsing : public Effect {
public:
  uint8_t color1R = 255, color1G = 0, color1B = 0;
  uint8_t color2R = 0, color2G = 0, color2B = 255;
  float   speed  = 0.5f; // Pulsing speed (Hz)
  float   _phase = 0.0f;

  const char* getName() override {
    return "solidpulsing";
  }
  const char* getDescription() override {
    return "Solid color pulsing between two colors";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.color1.r", &color1R, "Color1 R", "sldpls_c1r", 0, 255);
    console.addVar("fx.color1.g", &color1G, "Color1 G", "sldpls_c1g", 0, 255);
    console.addVar("fx.color1.b", &color1B, "Color1 B", "sldpls_c1b", 0, 255);
    console.addVar("fx.color2.r", &color2R, "Color2 R", "sldpls_c2r", 0, 255);
    console.addVar("fx.color2.g", &color2G, "Color2 G", "sldpls_c2g", 0, 255);
    console.addVar("fx.color2.b", &color2B, "Color2 B", "sldpls_c2b", 0, 255);
    console.addVar("fx.speed", &speed, "Pulse speed (Hz)", "sldpls_speed", 0.01f, 5.0f);
    console.addVar("fx._phase", &_phase);
  }

  void update(LedLayer& layer) override {
    int len = layer.size();
    _phase += speed * 0.10472f; // ~2*PI/60 for 60 FPS
    if (_phase > 6.28319f) _phase -= 6.28319f;
    float t = (sin(_phase) * 0.5f) + 0.5f;
    CRGB  c1(color1R, color1G, color1B);
    CRGB  c2(color2R, color2G, color2B);
    CRGB  out = blend(c1, c2, (uint8_t)(t * 255));
    for (int i = 0; i < len; i++) {
      layer.setPixel(i, CRGB16(out));
    }
  }
};
