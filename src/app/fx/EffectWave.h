#pragma once
#include <FastLED.h>
#include "Effect.h"

class EffectWave : public Effect {
public:
  float speed      = 1.0f;   // Speed of wave movement
  float frequency  = 1.0f;   // Number of waves across the strip
  float amplitude  = 1.0f;   // Amplitude of brightness (0-1)
  float hueSpeed   = 1.0f;   // Speed of hue cycling
  float _phase     = 0.0f;   // Internal phase for animation
  float _hue       = 0.0f;   // Internal hue

  const char* getName() override {
    return "wave";
  }
  const char* getDescription() override {
    return "Sine wave of brightness with cycling color";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.speed", &speed, "Wave speed", "wave_speed");
    console.addVar("fx.frequency", &frequency, "Wave frequency", "wave_freq");
    console.addVar("fx.amplitude", &amplitude, "Wave amplitude", "wave_amp");
    console.addVar("fx.hueSpeed", &hueSpeed, "Wave hue speed", "wave_huespd");
    console.addVar("fx._phase", &_phase);
    console.addVar("fx._hue", &_hue);
  }

  void update(LedLayer& layer) override {
    int len = layer.size();
    _phase += speed;
    _hue += hueSpeed;
    for (int i = 0; i < len; i++) {
      float pos = (float)i / (float)len;
      float wave = (sin(2.0f * 3.14159f * (frequency * pos + _phase / len)) + 1.0f) * 0.5f;
      float bright = wave * amplitude * 255.0f;
      CRGB rgb;
      hsv2rgb_rainbow(CHSV((uint8_t)_hue, 255, (uint8_t)bright), rgb);
      layer.setPixel(i, CRGB16(rgb));
    }
  }
};
