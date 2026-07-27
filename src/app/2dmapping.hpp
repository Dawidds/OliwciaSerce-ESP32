#pragma once
#include <Point2d16.h>
#include <vector>

// Physical LED positions (16 LEDs in heart shape)
// Coordinates: real-world millimeters mapped to int16_t range (-32768..32767)
const Point2d16 heartCoords[16] = {{6600, -18900}, {11700, -12690}, {20200, -1350},   {25200, 5265},
                                   {30300, 23625}, {17400, 20250},  {12400, 14445},   {2500, 4455},
                                   {-2500, 4455},  {-12400, 14445}, {-17400, 20250},  {-30300, 23625},
                                   {-25200, 5265}, {-20200, -1350}, {-11700, -12690}, {-6600, -18900}};

// 16-point subpixel offsets using Vogel spiral (quasi-uniform disk distribution)
// Pattern is deterministic and rotationally balanced
// Scale these by ssRadius to control actual offset distance
const Point2d16 subpixelOffsets[16] = {
  {0, 0},       // Center point
  {707, 0},     // Right
  {-354, 612},  // Upper left
  {-354, -612}, // Lower left
  {966, 259},   // Right-up
  {259, 966},   // Up-right
  {-707, 707},  // Upper left diagonal
  {-966, -259}, // Left-down
  {-259, -966}, // Down-left
  {500, -866},  // Lower right
  {866, 500},   // Upper right
  {-866, 500},  // Upper left
  {0, -1000},   // Down
  {1000, 0},    // Right (far)
  {-500, 866},  // Upper left
  {500, 866}    // Upper right
};

// Global 2D bounds for effects (auto-computed from heartCoords or manually set)
struct Bounds2D {
  int32_t minX = -32768;
  int32_t maxX = 32767;
  int32_t minY = -32768;
  int32_t maxY = 32767;

  void computeFromHeartCoords(int32_t margin = 2000) {
    minX = 32767;
    maxX = -32768;
    minY = 32767;
    maxY = -32768;

    for (int i = 0; i < 16; i++) {
      if (heartCoords[i].x < minX)
        minX = heartCoords[i].x;
      if (heartCoords[i].x > maxX)
        maxX = heartCoords[i].x;
      if (heartCoords[i].y < minY)
        minY = heartCoords[i].y;
      if (heartCoords[i].y > maxY)
        maxY = heartCoords[i].y;
    }

    minX -= margin;
    maxX += margin;
    minY -= margin;
    maxY += margin;
  }

  bool contains(int32_t x, int32_t y) const {
    return x >= minX && x <= maxX && y >= minY && y <= maxY;
  }
};

// Global instance
extern Bounds2D globalBounds2D;

// Build virtual coordinate map for supersampling
// numPhysical: number of physical LEDs (16)
// supersampling: factor (16 = 256 virtual pixels total)
// ssRadius: scaling factor for subpixel offsets (1000 = use offsets as-is)
inline std::vector<Point2d16> buildVirtualMap(int numPhysical, int supersampling, int16_t ssRadius = 1500) {
  std::vector<Point2d16> virtualMap;
  virtualMap.reserve(numPhysical * supersampling);

  for (int phys = 0; phys < numPhysical; phys++) {
    Point2d16 physCenter = heartCoords[phys];

    // Calculate maximum offset needed for this physical pixel
    int32_t maxOffsetNeeded = 0;
    for (int sub = 0; sub < supersampling; sub++) {
      int32_t offsetX   = ((int32_t)subpixelOffsets[sub].x * ssRadius) / 1000;
      int32_t offsetY   = ((int32_t)subpixelOffsets[sub].y * ssRadius) / 1000;
      int32_t absOffset = max(abs(offsetX), abs(offsetY));
      if (absOffset > maxOffsetNeeded)
        maxOffsetNeeded = absOffset;
    }

    // Check if we'd overflow and calculate scale factor
    float   scaleFactor = 1.0f;
    int32_t maxX        = (int32_t)physCenter.x + maxOffsetNeeded;
    int32_t minX        = (int32_t)physCenter.x - maxOffsetNeeded;
    int32_t maxY        = (int32_t)physCenter.y + maxOffsetNeeded;
    int32_t minY        = (int32_t)physCenter.y - maxOffsetNeeded;

    if (maxX > 32767 || minX < -32768 || maxY > 32767 || minY < -32768) {
      // Calculate how much we need to scale down to fit
      float scaleX = 1.0f;
      float scaleY = 1.0f;

      if (maxX > 32767)
        scaleX = (32767.0f - physCenter.x) / maxOffsetNeeded;
      if (minX < -32768)
        scaleX = min(scaleX, (physCenter.x + 32768.0f) / maxOffsetNeeded);
      if (maxY > 32767)
        scaleY = (32767.0f - physCenter.y) / maxOffsetNeeded;
      if (minY < -32768)
        scaleY = min(scaleY, (physCenter.y + 32768.0f) / maxOffsetNeeded);

      scaleFactor = min(scaleX, scaleY);
    }

    // Generate virtual pixels with scaled offsets
    for (int sub = 0; sub < supersampling; sub++) {
      int32_t offsetX = ((int32_t)subpixelOffsets[sub].x * ssRadius) / 1000;
      int32_t offsetY = ((int32_t)subpixelOffsets[sub].y * ssRadius) / 1000;

      // Apply scale factor only if needed
      if (scaleFactor < 1.0f) {
        offsetX = (int32_t)(offsetX * scaleFactor);
        offsetY = (int32_t)(offsetY * scaleFactor);
      }

      Point2d16 virtualPos;
      virtualPos.x = physCenter.x + (int16_t)offsetX;
      virtualPos.y = physCenter.y + (int16_t)offsetY;

      virtualMap.push_back(virtualPos);
    }
  }

  return virtualMap;
}