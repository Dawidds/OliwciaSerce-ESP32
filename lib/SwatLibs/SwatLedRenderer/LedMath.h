#pragma once
#include <Arduino.h>
#include <math.h>

namespace LedMath {

//-- TYPES ---------------------------------------------------------------------
typedef uint16_t fract16; // 0..65535 representing 0.0..1.0

//-- CONSTANTS -----------------------------------------------------------------
constexpr fract16 FRACT16_MAX = 65535;
constexpr fract16 FRACT16_HALF = 32768;

//-- BASIC MATH ----------------------------------------------------------------

// Scale a 16-bit value by a 16-bit fraction (0..65535)
// Returns (value * scale) / 65536
// Note: Optimized to return 'value' when scale is max
inline uint16_t scale16(uint16_t value, fract16 scale) {
  if (scale == FRACT16_MAX) return value;
  return ((uint32_t)value * scale) >> 16;
}

// Linear interpolation between start and end by fraction
// fract: 0 = start, 65535 = end
inline uint16_t lerp16(uint16_t start, uint16_t end, fract16 fract) {
  if (start == end) return start;
  if (fract == 0) return start;
  if (fract == FRACT16_MAX) return end;

  if (end > start) {
    return start + scale16(end - start, fract);
  } else {
    return start - scale16(start - end, fract);
  }
}

// Blend two values (alias for lerp)
inline uint16_t blend16(uint16_t a, uint16_t b, fract16 amount) {
  return lerp16(a, b, amount);
}

// Clamp value between min and max
inline uint16_t clamp16(uint16_t x, uint16_t minVal, uint16_t maxVal) {
  if (x < minVal) return minVal;
  if (x > maxVal) return maxVal;
  return x;
}

//-- EASING FUNCTIONS (Quadratic) ----------------------------------------------

// Ease In (t^2) - Starts slow, accelerates
inline uint16_t easeIn16(fract16 t) {
  return scale16(t, t);
}

// Ease Out (1 - (1-t)^2) - Starts fast, decelerates
inline uint16_t easeOut16(fract16 t) {
  fract16 inv = FRACT16_MAX - t;
  return FRACT16_MAX - scale16(inv, inv);
}

// Ease In/Out - Accelerates then decelerates
inline uint16_t easeInOut16(fract16 t) {
  if (t < FRACT16_HALF) {
    // 2 * t * t
    // t < 32768, so t*t fits in uint32
    return ((uint32_t)t * t) >> 15; // Divide by 32768 instead of 65536 (multiply by 2)
  } else {
    // 1 - 2 * (1-t)^2
    fract16 inv = FRACT16_MAX - t;
    uint16_t invSq2 = ((uint32_t)inv * inv) >> 15;
    return FRACT16_MAX - invSq2;
  }
}

//-- FLOAT OVERLOADS -----------------------------------------------------------

inline uint16_t easeIn(float t) {
  if (t <= 0.0f) return 0;
  if (t >= 1.0f) return FRACT16_MAX;
  return easeIn16((fract16)(t * 65535.0f));
}

inline uint16_t easeOut(float t) {
  if (t <= 0.0f) return 0;
  if (t >= 1.0f) return FRACT16_MAX;
  return easeOut16((fract16)(t * 65535.0f));
}

inline uint16_t easeInOut(float t) {
  if (t <= 0.0f) return 0;
  if (t >= 1.0f) return FRACT16_MAX;
  return easeInOut16((fract16)(t * 65535.0f));
}

inline uint16_t lerp(float start, float end, float t) {
  return lerp16((uint16_t)start, (uint16_t)end, (fract16)(t * 65535.0f));
}

} // namespace LedMath
