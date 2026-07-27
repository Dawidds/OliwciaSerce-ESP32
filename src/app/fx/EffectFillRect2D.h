#pragma once
#include <FastLED.h>

#include "../2dmapping.hpp"
#include "Effect.h"

class EffectFillRect2D : public Effect {
public:
  // Rectangle corners (defaults for horizontal progress bar)
  float x1 = -32300.0f; // Start at left edge
  float y1 = -25900.0f; // Bottom edge
  float x2 = -32300.0f; // Start at left edge (will move right)
  float y2 = 25625.0f;  // Top edge

  // Speeds (progress bar: only x2 moves)
  float x1Speed = 0.0f;
  float y1Speed = 0.0f;
  float x2Speed = 300.0f; // Move right edge rightward
  float y2Speed = 0.0f;

  // Colors (separate R,G,B components, 0-255 range)
  uint8_t colorR = 255;
  uint8_t colorG = 100;
  uint8_t colorB = 0;

  uint8_t bgColorR = 0;
  uint8_t bgColorG = 0;
  uint8_t bgColorB = 50;

  // Debug
  int debugCounter = 0;

  const char* getName() override {
    return "fillrect2d";
  }

  const char* getDescription() override {
    return "2D bouncing rectangle fill based on physical LED coordinates";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.x1", &x1, "Rectangle corner X1", "fxRect_x1");
    console.addVar("fx.y1", &y1, "Rectangle corner Y1", "fxRect_y1");
    console.addVar("fx.x2", &x2, "Rectangle corner X2", "fxRect_x2");
    console.addVar("fx.y2", &y2, "Rectangle corner Y2", "fxRect_y2");

    console.addVar("fx.x1Speed", &x1Speed, "X1 movement speed", "fxRect_x1Spd");
    console.addVar("fx.y1Speed", &y1Speed, "Y1 movement speed", "fxRect_y1Spd");
    console.addVar("fx.x2Speed", &x2Speed, "X2 movement speed", "fxRect_x2Spd");
    console.addVar("fx.y2Speed", &y2Speed, "Y2 movement speed", "fxRect_y2Spd");

    console.addVar("fx.color.r", &colorR, "Fill color red (0-255)", "fxRect_cR", 0, 255);
    console.addVar("fx.color.g", &colorG, "Fill color green (0-255)", "fxRect_cG", 0, 255);
    console.addVar("fx.color.b", &colorB, "Fill color blue (0-255)", "fxRect_cB", 0, 255);

    console.addVar("fx.bgColor.r", &bgColorR, "Background color red (0-255)", "fxRect_bgR", 0, 255);
    console.addVar("fx.bgColor.g", &bgColorG, "Background color green (0-255)", "fxRect_bgG", 0, 255);
    console.addVar("fx.bgColor.b", &bgColorB, "Background color blue (0-255)", "fxRect_bgB", 0, 255);
  }

  void update(LedLayer& layer) override {
    // 1. Update positions
    x1 += x1Speed;
    y1 += y1Speed;
    x2 += x2Speed;
    y2 += y2Speed;

    // 2. Bounce on bounds (each edge independently)
    bounceCoordinate(x1, x1Speed, globalBounds2D.minX, globalBounds2D.maxX);
    bounceCoordinate(y1, y1Speed, globalBounds2D.minY, globalBounds2D.maxY);
    bounceCoordinate(x2, x2Speed, globalBounds2D.minX, globalBounds2D.maxX);
    bounceCoordinate(y2, y2Speed, globalBounds2D.minY, globalBounds2D.maxY);

    // 3. Keep rectangle valid (ensure minimum size to prevent collapse)
    // REMOVED: Allow x1/x2 and y1/y2 to cross each other
    /*
    const float minSize = 2000.0f;
    if (x2 - x1 < minSize) {
      float center = (x1 + x2) / 2.0f;
      x1           = center - minSize / 2.0f;
      x2           = center + minSize / 2.0f;
      // Reverse both speeds when collapsed
      x1Speed = -x1Speed;
      x2Speed = -x2Speed;
    }
    if (y2 - y1 < minSize) {
      float center = (y1 + y2) / 2.0f;
      y1           = center - minSize / 2.0f;
      y2           = center + minSize / 2.0f;
      // Reverse both speeds when collapsed
      y1Speed = -y1Speed;
      y2Speed = -y2Speed;
    }
    */

    // Ensure coordinates are ordered correctly
    // REMOVED: We handle flipping in rendering now
    /*
    if (x1 > x2) {
      float temp = x1;
      x1         = x2;
      x2         = temp;
    }
    if (y1 > y2) {
      float temp = y1;
      y1         = y2;
      y2         = temp;
    }
    */

    // 4. Convert colors to CRGB16 (16-bit per channel for quality)
    CRGB16 fillColor       = CRGB16(colorR << 8, colorG << 8, colorB << 8);
    CRGB16 backgroundColor = CRGB16(bgColorR << 8, bgColorG << 8, bgColorB << 8);

    // 5. Draw to virtual pixels
    int len            = layer.size();
    int insideCount    = 0;
    int nullPointCount = 0;

    // Determine drawing bounds (flip if needed)
    float drawX1 = (x1 < x2) ? x1 : x2;
    float drawX2 = (x1 < x2) ? x2 : x1;
    float drawY1 = (y1 < y2) ? y1 : y2;
    float drawY2 = (y1 < y2) ? y2 : y1;

    for (int i = 0; i < len; i++) {
      const Point2d16* pt = layer.get2dPoint(i);
      if (pt) {
        // Test if point is inside rectangle
        if (pt->x >= drawX1 && pt->x <= drawX2 && pt->y >= drawY1 && pt->y <= drawY2) {
          layer.setPixel(i, fillColor);
          insideCount++;
        }
        else {
          layer.setPixel(i, backgroundColor);
        }
      }
      else {
        // Fallback if no 2D map
        layer.setPixel(i, backgroundColor);
        nullPointCount++;
      }
    }

    // Debug output every 100 frames
    debugCounter++;
    if (0 && debugCounter >= 100) {
      debugCounter = 0;
      SerialPrintf("FillRect2D: size=%d, inside=%d, null=%d, rect=[%.0f,%.0f to %.0f,%.0f]\n", len, insideCount,
                   nullPointCount, x1, y1, x2, y2);
      if (len > 0) {
        const Point2d16* firstPt = layer.get2dPoint(0);
        if (firstPt) {
          //   SerialPrintf("  First pixel coord: (%d, %d)\n", firstPt->x, firstPt->y);
        }
      }
    }
  }

private:
  // Bounce helper: if coord exceeds bounds, reflect speed and clamp position
  void bounceCoordinate(float& coord, float& speed, int32_t minBound, int32_t maxBound) {
    if (coord < minBound) {
      coord = minBound;
      if (speed < 0)
        speed = -speed;
    }
    else if (coord > maxBound) {
      coord = maxBound;
      if (speed > 0)
        speed = -speed;
    }
  }
};
