#pragma once
#include <FastLED.h>

#include "Effect.h"

class EffectCylon : public Effect {
public:
  float speed          = 1.0f;
  float fade           = 1.0f;   // 1-default equal, >1 - faster (will leave blank pixels), <1 - slower (leaves trail))
  float hueChangeSpeed = 0.241f; // how much hue will increase every animation step
  float hueChangeStep  = 5.0f;   // how much hue will increase on dot bounce
  float _pos           = 0.0f;
  float _hue           = -15.f;

  const char* getName() override {
    return "cylon";
  }
  const char* getDescription() override {
    return "Dot moving back and forth, leaving rainbow slowly fading trail";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.speed", &speed, "Cylon speed", "cylon_speed");
    console.addVar("fx.fade", &fade, "Cylon fade amount (1-default)", "cylon_fade");
    console.addVar("fx.hueSpeed", &hueChangeSpeed, "Cylon hue change speed", "cylon_huespd");
    console.addVar("fx.hueStep", &hueChangeStep, "Cylon hue change step", "cylon_huestp");
    console.addVar("fx._hue", &_hue);
    console.addVar("fx._pos", &_pos);
  }

  void update(LedLayer& layer) override {
    // 1. Fade to black
    if (fade > 0.5f) {
      float _fade = (fade * 400.0f) * abs(speed); // Convert to per-frame
      layer.fadeToBlackBy((uint16_t)_fade);
    }

    // 2. Move Dot
    float _posLast = _pos;
    _pos += speed;
    int len = layer.size();

    // Bounce logic
    if (_pos >= len - 1) {
      _pos = len - 1;
      _hue += hueChangeStep;
      speed = -speed;
    }
    else if (_pos <= 0) {
      _pos = 0;
      _hue += hueChangeStep;
      speed = -speed;
      if (speed < 0) speed = -speed; // Safety
    }

    // 3. Draw Dot, ensuring that if it moved through multiple pixels (if abs(speed)>1) we draw on all
    int posStart = (int)min(_posLast, _pos);
    int posEnd   = (int)max(_posLast, _pos);
    for (int p = posStart; p <= posEnd; p++) {
      CRGB rgb;
      hsv2rgb_rainbow(CHSV((uint8_t)_hue, 255, 255), rgb);
      layer.setPixel(p, CRGB16(rgb));
    }

    // layer.setPixel((int)pos, hsv2rgb_rainbow_moje((uint16_t)(hue * 257), 65535, 65535));

    _hue += hueChangeSpeed; // Cycle hue
  }
};
