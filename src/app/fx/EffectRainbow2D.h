#pragma once
#include "../2dmapping.hpp"
#include "Effect.h"
#include <FastLED.h>

class EffectRainbow2D : public Effect {
public:
  float   scale       = 1.0f; // 1.0 = full rainbow across heart width
  float   speed       = 0.5f; // Hue shift speed
  float   hueOffset   = 0.0f; // Initial hue offset
  float   _phase      = 0.0f;
  uint8_t mode        = 0;    // 0 = linear, 1 = radial
  float   linearAngle = 0.0f; // degrees, 0 = right, 90 = up
  float   radialX     = 0.0f; // -10 to 10, default 0
  float   radialY     = 0.0f; // -10 to 10, default 0

  // Helper: map -1..1 to coordinate system
  int32_t mapCoord(float val, int32_t min, int32_t max) {
    // val in -10..10, map -1..1 to min..max
    float norm = val / 10.0f; // -1..1
    return (int32_t)(min + (max - min) * (norm + 1.0f) / 2.0f);
  }

  const char* getName() override {
    return "rainbow2d";
  }
  const char* getDescription() override {
    return "2D rainbow left-to-right (vertical lines same color)";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.scale", &scale, "Rainbow scale", "fxRnb2d_scl", 0.01f, 5.0f);
    console.addVar("fx.speed", &speed, "Rainbow speed", "fxRnb2d_spd", 0.0f, 5.0f);
    console.addVar("fx.hueOfs", &hueOffset, "Hue offset", "fxRnb2d_hofs", 0.0f, 255.0f);
    console.addVar("fx.mode", &mode, "Mode: 0=linear, 1=radial", "fxRnb2d_mode", 0, 1);
    console.addVar("fx.linear.angle", &linearAngle, "Linear angle (deg)", "fxRnb2d_angl", 0.0f, 360.0f);
    console.addVar("fx.radial.x", &radialX, "Radial X (-10..10)", "fxRnb2d_rdx", -10.0f, 10.0f);
    console.addVar("fx.radial.y", &radialY, "Radial Y (-10..10)", "fxRnb2d_rdy", -10.0f, 10.0f);
    console.addVar("fx._phase", &_phase);
  }

  void update(LedLayer& layer) override {
    // linearAngle = 0;
    // mode = 0;
    int len = layer.size();
    _phase += speed;
    for (int i = 0; i < len; i++) {
      const Point2d16* pt  = layer.get2dPoint(i);
      float            x   = pt ? pt->x : (float)i;
      float            y   = pt ? pt->y : 0.0f;
      float            hue = hueOffset;
      if (mode == 0) { // linear
                       // Compute direction vector from angle
        float angleRad = linearAngle * 3.14159265f / 180.0f;
        float dx       = cosf(angleRad);
        float dy       = sinf(angleRad);
        // Print direction vector for diagnostics
        // SerialPrintf("Rainbow2D: dx=%.2f dy=%.2f angle=%.2f\n", dx, dy, linearAngle);
        // Project (x,y) onto direction
        float denom = (globalBounds2D.maxX - globalBounds2D.minX) * fabs(dx) +
                      (globalBounds2D.maxY - globalBounds2D.minY) * fabs(dy);
        float norm  = 0.5f;
        if (fabs(denom) > 1.0f && (fabs(dx) > 0.0001f || fabs(dy) > 0.0001f)) {
          norm = ((x - globalBounds2D.minX) * dx + (y - globalBounds2D.minY) * dy) / denom;
          if (norm < 0.0f) norm = 0.0f;
          if (norm > 1.0f) norm = 1.0f;
        }
        // SerialPrintf("Rainbow2D: norm=%.2f denom=%.2f angle=%.2f\n", norm, denom, linearAngle);
        hue += norm * 255.0f * scale + _phase;
      }
      else { // radial
        int32_t cx   = mapCoord(radialX, globalBounds2D.minX, globalBounds2D.maxX);
        int32_t cy   = mapCoord(radialY, globalBounds2D.minY, globalBounds2D.maxY);
        float   dist = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
        float   maxDist =
          sqrtf((globalBounds2D.maxX - globalBounds2D.minX) * (globalBounds2D.maxX - globalBounds2D.minX) +
                (globalBounds2D.maxY - globalBounds2D.minY) * (globalBounds2D.maxY - globalBounds2D.minY)) /
          2.0f;
        float norm = dist / maxDist;
        hue += norm * 255.0f * scale + _phase;
      }
      // Wrap hue to 0..255 range
      float wrappedHue = fmodf(hue, 255.0f);
    //   SerialPrintf("  pixel=%d x=%.2f y=%.2f hue=%.2f wrappedHue=%.2f\n", i, x, y, hue, wrappedHue);
      if (wrappedHue < 0.0f) wrappedHue += 255.0f;
      CRGB rgb;
      hsv2rgb_rainbow(CHSV((uint8_t)wrappedHue, 255, 255), rgb);
      layer.setPixel(i, CRGB16(rgb));
    //   SerialPrintf("END\n");
    }
    // SerialPrintf("===FRAMEEND. _phase=%f===\n", _phase);
  }
};
