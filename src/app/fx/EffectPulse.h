#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectPulse : public Effect {
public:
  float speed    = 1.0f; // Speed of pulse expansion/contraction
  float width    = 3.0f; // Width of the pulse (softness)
  float hueSpeed = 1.0f; // Speed of hue cycling
  float center   = 8.0f; // Center of the pulse (default: middle of 16)
  float _phase   = 0.0f; // Internal phase for animation
  float _hue     = 0.0f; // Internal hue

  const char* getName() override {
    return "pulse";
  }
  const char* getDescription() override {
    return "Soft pulse radiating from center, color cycling";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.speed", &speed, "Pulse speed", "pulse_speed");
    console.addVar("fx.width", &width, "Pulse width", "pulse_width");
    console.addVar("fx.hueSpeed", &hueSpeed, "Pulse hue speed", "pulse_huespd");
    console.addVar("fx.center", &center, "Pulse center", "pulse_center");
    console.addVar("fx._phase", &_phase);
    console.addVar("fx._hue", &_hue);
  }

  void update(LedLayer& layer) override {
    int len = layer.size();
    _phase += speed;
    _hue += hueSpeed;
    // Pulse radius oscillates between 0 and max
    float maxRadius = (float)len / 2.0f;
    float radius    = (sin(_phase * 0.05f) * 0.5f + 0.5f) * maxRadius;
    for (int i = 0; i < len; i++) {
      float dist   = fabsf((float)i - center);
      float bright = expf(-powf((dist - radius) / width, 2.0f)); // Gaussian falloff
      CRGB  rgb;
      hsv2rgb_rainbow(CHSV((uint8_t)_hue, 255, (uint8_t)(bright * 255.0f)), rgb);
      layer.setPixel(i, CRGB16(rgb));
    }
  }
};
