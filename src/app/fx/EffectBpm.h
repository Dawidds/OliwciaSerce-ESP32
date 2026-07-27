#pragma once
#include "Effect.h"
#include <FastLED.h>

class EffectBpm : public Effect {
public:
  uint8_t bgR = 255, bgG = 0, bgB = 0;
  uint8_t fgR = 200, fgG = 0, fgB = 0;
  float   bpm                 = 18.0f;  // Beats per minute
  float   beatWidth           = 0.115f; // Fraction of cycle for each beat
  float   doubleBeatGap       = 0.04f;  // Gap between double beats (fraction)
  float   secondBeepIntensity = 1.0f;   // 0-1, multiplier for second beep
  float   _phase              = 0.0f;

  const char* getName() override {
    return "bpm";
  }
  const char* getDescription() override {
    return "Heart beat (double-beep) mono effect";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.bg.r", &bgR, "Background R", "bpm_bg_r", 0, 255);
    console.addVar("fx.bg.g", &bgG, "Background G", "bpm_bg_g", 0, 255);
    console.addVar("fx.bg.b", &bgB, "Background B", "bpm_bg_b", 0, 255);
    console.addVar("fx.fg.r", &fgR, "Foreground R", "bpm_fg_r", 0, 255);
    console.addVar("fx.fg.g", &fgG, "Foreground G", "bpm_fg_g", 0, 255);
    console.addVar("fx.fg.b", &fgB, "Foreground B", "bpm_fg_b", 0, 255);
    console.addVar("fx.bpm", &bpm, "Beats per minute", "bpm_bpm", 0.000001f, 1000);
    console.addVar("fx.beatWidth", &beatWidth, "Beat width (fraction)", "bpm_bw", 0.01f, 0.5f);
    console.addVar("fx.doubleBeatGap", &doubleBeatGap, "Double beat gap (fraction)", "bpm_gap", 0.01f, 0.5f);
    console.addVar("fx.sndbintsty", &secondBeepIntensity, "2nd beep intensity", "bpm_sndbint", 0.0f, 1.0f);
    console.addVar("fx._phase", &_phase);
  }

  void update(LedLayer& layer) override {
    int   len            = layer.size();
    float secondsPerBeat = 60.0f / bpm;
    float frameTime      = 1.0f / 60.0f; // Assume 60 FPS
    _phase += frameTime / secondsPerBeat;
    if (_phase > 1.0f) _phase -= 1.0f;

    // Double-beat: first at 0, second at (beatWidth + doubleBeatGap)
    float t  = _phase;
    float v  = 0.0f;
    float b1 = smoothstep(0.0f, beatWidth, t) * (1.0f - smoothstep(beatWidth, beatWidth + 0.01f, t));
    float b2 = smoothstep(beatWidth + doubleBeatGap, beatWidth * 2 + doubleBeatGap, t) *
               (1.0f - smoothstep(beatWidth * 2 + doubleBeatGap, beatWidth * 2 + doubleBeatGap + 0.01f, t));
    b2 *= secondBeepIntensity;
    v = b1 + b2;
    v = powf(v, 0.7f); // Sharper but smooth
    if (v > 1.0f) v = 1.0f;

    CRGB bg(bgR, bgG, bgB);
    CRGB fg(fgR, fgG, fgB);
    CRGB out = blend(bg, fg, (uint8_t)(v * 255));
    for (int i = 0; i < len; i++) {
      layer.setPixel(i, CRGB16(out));
    }
  }

  // Smoothstep helper
  float smoothstep(float edge0, float edge1, float x) {
    float t = constrain((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
  }
};
