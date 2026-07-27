#pragma once
#include <Arduino.h>
#include <FastLED.h>
#include <math.h>

#include "CRGB16.h"
#include "LedLayer.h"

class RenderPipeline {
private:
  // Config
  static const int NUM_PHYSICAL  = 16;
  static const int SUPERSAMPLING = 16;
  static const int NUM_VIRTUAL   = NUM_PHYSICAL * SUPERSAMPLING;

  CRGB     correction  = CRGB(255, 255, 255);
  uint16_t blackCutoff = 12; // Minimum value to attempt dithering (default 8/65535)

  // Buffers
  LedLayer mainLayer;                    // Animation draws here (100Hz)
  CRGB16   physicalBuffer[NUM_PHYSICAL]; // Downsampled & Gamma corrected (Shared)

  struct {           // Dithering State
    int32_t r, g, b; // Error accumulators (signed to handle overshoots safely)
  } ditherErrors[NUM_PHYSICAL];

  uint16_t          gammaLUT[257];
  SemaphoreHandle_t bufferLock;

public:
  RenderPipeline() : mainLayer(NUM_VIRTUAL) {
    bufferLock = xSemaphoreCreateMutex();

    for (int i = 0; i < NUM_PHYSICAL; i++) {
      ditherErrors[i] = {0, 0, 0};
    }
    setGamma(2.4f);
  }

  void setCorrection(const CRGB& corr) {
    correction = corr;
  }
  void setBlackCutoff(uint16_t cutoff) {
    blackCutoff = cutoff;
  }

  void setGamma(float gamma) {
    for (int i = 0; i < 257; i++) {
      float v = i / 255.0f;
      if (v > 1.0f) v = 1.0f;
      // Map 0.0-1.0 to 0-65535 with gamma curve
      gammaLUT[i] = (uint16_t)(pow(v, gamma) * 65535.0f + 0.5f);
    }
  }

  // --- STAGE 1: Animation Context (Run at 100Hz) ---

  LedLayer& getLayer() {
    return mainLayer;
  }
  CRGB16* getVirtualBuffer() {
    return mainLayer.getData();
  }
  int getVirtualLength() {
    return NUM_VIRTUAL;
  }
  int getPhysicalLength() {
    return NUM_PHYSICAL;
  }
  bool brightnessClamped = false; // set by show() to be checked by system somethinng

  // Thread-safe getter for physical pixel
  CRGB16 getPhysicalPixel(int index) {
    CRGB16 pixel;
    xSemaphoreTake(bufferLock, portMAX_DELAY);
    if (index >= 0 && index < NUM_PHYSICAL) {
      pixel = physicalBuffer[index];
    }
    xSemaphoreGive(bufferLock);
    return pixel;
  }

  // Getter for logical pixel (averaged virtual pixels, before gamma)
  CRGB16 getLogicalPixel(int physicalIndex) {
    return mainLayer.getDownsampledPixel(physicalIndex, SUPERSAMPLING);
  }

  // Helper to set pixel from HSV (converts to 16-bit RGB)
  void setPixelColor(int index, const CHSV& hsv) {
    if (index >= 0 && index < NUM_VIRTUAL) {
      CRGB rgb;
      hsv2rgb_rainbow(hsv, rgb);
      mainLayer.setPixel(index, CRGB16(rgb));
    }
  }

  void clear() {
    mainLayer.clear();
  }

  void processFrame(bool applyMirror, bool applyFlip) {
    brightnessClamped = false;
    // 1. Downsample (Virtual -> Temp Physical)
    CRGB16   tempPhysical[NUM_PHYSICAL];
    LedLayer layerCopy(0);

    if (applyMirror) {
      layerCopy = mainLayer;
      layerCopy.downsample(2);
      layerCopy.mirror(applyFlip);
    }
    else {
      layerCopy = mainLayer;
    }

    // 1. Downsample with Gamma Correction (Virtual -> Physical)
    // We do this manually to apply gamma BEFORE averaging to conserve energy
    // (Linear Light Downsampling)

    const CRGB16* virtualPixels = layerCopy.getData();
    int           virtualLen    = layerCopy.size();
    int           step          = virtualLen / NUM_PHYSICAL;
    if (step < 1) step = 1;

    xSemaphoreTake(bufferLock, portMAX_DELAY);
    for (int i = 0; i < NUM_PHYSICAL; i++) {
      uint32_t sumR = 0, sumG = 0, sumB = 0;
      int      count = 0;

      for (int j = 0; j < step; j++) {
        int vIdx = i * step + j;
        if (vIdx < virtualLen) {
          CRGB16 p = virtualPixels[vIdx];
          // Apply Gamma to each virtual pixel individually


          // Calculate and clamp max luminance - avoid applying gamma separately ro RGB to not
          uint32_t luminance               = (uint32_t)p.r + (uint32_t)p.g + (uint32_t)p.b;
          float    maxLuminanceClampFactor = 1.0f;
          luminance                        = (uint32_t)(luminance * 3 * maxLuminanceClampFactor);
          if (luminance > UINT16_MAX) {
            luminance         = UINT16_MAX;
            brightnessClamped = true;
          }
          luminance = applyGamma((uint16_t)luminance);

          sumR += (uint16_t)((p.r * luminance) >> 16);
          sumG += (uint16_t)((p.g * luminance) >> 16);
          sumB += (uint16_t)((p.b * luminance) >> 16);
          count++;
        }
      }

      if (count > 0) {
        // Average the gamma-corrected (linear light) values
        physicalBuffer[i].r = sumR / count;
        physicalBuffer[i].g = sumG / count;
        physicalBuffer[i].b = sumB / count;
      }
      else {
        physicalBuffer[i] = CRGB16(0, 0, 0);
      }

      // Apply Color Correction (Linear Space)
      if (correction.r != 255) physicalBuffer[i].r = ((uint32_t)physicalBuffer[i].r * correction.r) >> 8;
      if (correction.g != 255) physicalBuffer[i].g = ((uint32_t)physicalBuffer[i].g * correction.g) >> 8;
      if (correction.b != 255) physicalBuffer[i].b = ((uint32_t)physicalBuffer[i].b * correction.b) >> 8;
    }
    xSemaphoreGive(bufferLock);

    /* OLD PIPELINE (Downsample -> Gamma) - Causes pulsing
    for (int i = 0; i < NUM_PHYSICAL; i++) {
      tempPhysical[i] = layerCopy.getDownsampledPixel(i, SUPERSAMPLING);

      // Apply Color Correction (Linear space)
      // Applying this before Gamma is correct: it normalizes the LED emitters
      if (correction.r != 255)
        tempPhysical[i].r = ((uint32_t)tempPhysical[i].r * correction.r) >> 8;
      if (correction.g != 255)
        tempPhysical[i].g = ((uint32_t)tempPhysical[i].g * correction.g) >> 8;
      if (correction.b != 255)
        tempPhysical[i].b = ((uint32_t)tempPhysical[i].b * correction.b) >> 8;
    }

    // 2. Apply Gamma (Temp Physical -> Shared Physical)
    xSemaphoreTake(bufferLock, portMAX_DELAY);
    for (int i = 0; i < NUM_PHYSICAL; i++) {
      uint16_t r = tempPhysical[i].r;
      uint16_t g = tempPhysical[i].g;
      uint16_t b = tempPhysical[i].b;

      uint16_t referenceVal;

      if (1) {
        // NEW METHOD: Weighted Perceived Luminance (Y)
        // Standard coefficients for human eye: 0.2126R + 0.7152G + 0.0722B
        // Using integer math: (r*54 + g*183 + b*19) / 256
        // referenceVal = (uint16_t)(((uint32_t)r * 54 + (uint32_t)g * 183 + (uint32_t)b * 19) >>
        // 8); referenceVal = (uint16_t)(((uint32_t)r * 70 + (uint32_t)g * 141 + (uint32_t)b * 45)
        // >> 8); referenceVal = (uint16_t)(((uint32_t)r * 74 + (uint32_t)g * 124 + (uint32_t)b *
        // 58) >> 8); referenceVal = (uint16_t)(((uint32_t)r * 89 + (uint32_t)g * 109 + (uint32_t)b
        // * 58) >> 8); referenceVal = (uint16_t)(((uint32_t)r * 95 + (uint32_t)g * 103 +
        // (uint32_t)b * 58) >> 8); referenceVal = (uint16_t)(((uint32_t)r * 91 + (uint32_t)g * 98 +
        // (uint32_t)b * 67) >> 8); referenceVal = (uint16_t)(((uint32_t)r * 87 + (uint32_t)g * 94 +
        // (uint32_t)b * 75) >> 8);
        // referenceVal = (uint16_t)(((uint32_t)r * 85 + (uint32_t)g * 86 + (uint32_t)b * 85) >> 8);
        // referenceVal = (uint16_t)((uint32_t)r + (uint32_t)g + (uint32_t)b) / 3;
        uint32_t sum = (uint32_t)r + (uint32_t)g + (uint32_t)b;
        if (sum > 65535) {
          // SerialPrintf("Clipping sum %lu to 65535 by %.1f%%\n", sum, (sum / 65536.f - 1.f) * 100.0f);
          sum = 65535;
          brightnessClamped = true;
        }
        referenceVal = (uint16_t)sum;
        // SerialPrintf("RefVal R:%d G:%d B:%d => Y:%d\n", r, g, b, referenceVal);
      } else {
        // OLD METHOD: Maximum Channel (Value)
        uint16_t maxV = r;
        if (g > maxV)
          maxV = g;
        if (b > maxV)
          maxV = b;
        referenceVal = maxV;
      }

      if (referenceVal > 0) {
        ;
        uint16_t gammaVal = applyGamma(referenceVal);

        // Calculate the scaling ratio.
        // We use uint64_t for the intermediate product if needed,
        // but (32-bit * 16-bit) / 16-bit works fine here.
        // The ESP32-C3 hardware divider handles this 32-bit division well.
        // FIX: When gamma > 1, gammaVal can be significantly smaller than referenceVal for mid-tones,
        // but for max brightness (referenceVal near 65535), gammaVal should also be near 65535.
        // The issue is likely precision loss or overflow if not careful.
        // Let's use 64-bit math to be safe and ensure full range.

        physicalBuffer[i].r = (uint16_t)(((uint64_t)r * gammaVal) / referenceVal);
        physicalBuffer[i].g = (uint16_t)(((uint64_t)g * gammaVal) / referenceVal);
        physicalBuffer[i].b = (uint16_t)(((uint64_t)b * gammaVal) / referenceVal);
      } else {
        physicalBuffer[i] = CRGB16(0, 0, 0);
      }
    }
    xSemaphoreGive(bufferLock);
    */
  }

  // --- STAGE 2: Driver Context (Run at 400Hz+) ---

  void show(CRGB* outputLeds, uint8_t masterBrightness = 255) {
    xSemaphoreTake(bufferLock, portMAX_DELAY);

    for (int i = 0; i < NUM_PHYSICAL; i++) {
      // Apply master brightness here in 16-bit space before dithering
      CRGB16 pixel = physicalBuffer[i];
      if (masterBrightness < 255) {
        pixel.r = (uint32_t)pixel.r * masterBrightness / 255;
        pixel.g = (uint32_t)pixel.g * masterBrightness / 255;
        pixel.b = (uint32_t)pixel.b * masterBrightness / 255;
      }

      // Apply Black Cutoff (Deadzone)
      // If value is too low, force to 0 to prevent low-frequency dithering blink
      if (pixel.r < blackCutoff) pixel.r = 0;
      if (pixel.g < blackCutoff) pixel.g = 0;
      if (pixel.b < blackCutoff) pixel.b = 0;

      outputLeds[i] = applyDithering(i, pixel);
    }

    xSemaphoreGive(bufferLock);

    // Push to strip (this takes time, do it outside lock)
    FastLED.show();
  }

  // Interpolated Gamma Lookup
  uint16_t applyGamma(uint16_t input) {
    // Input is 0-65535
    uint8_t index    = input >> 8;   // Top 8 bits = LUT index
    uint8_t fraction = input & 0xFF; // Bottom 8 bits = interpolation

    uint16_t val1 = gammaLUT[index];
    uint16_t val2 = gammaLUT[index + 1]; // Ensure LUT has 257 entries

    // Linear interpolation: val1 + (diff * fraction / 256)
    return val1 + (((val2 - val1) * fraction) >> 8);
  }

private:
  // Temporal Dithering
  CRGB applyDithering(int pixelIdx, CRGB16 target) {
    // Red Channel
    int32_t valR             = target.r + ditherErrors[pixelIdx].r;
    uint8_t outR             = (valR < 0) ? 0 : (valR > 65535 ? 255 : (valR >> 8));
    ditherErrors[pixelIdx].r = valR - (outR * 257);

    // Green Channel
    int32_t valG             = target.g + ditherErrors[pixelIdx].g;
    uint8_t outG             = (valG < 0) ? 0 : (valG > 65535 ? 255 : (valG >> 8));
    ditherErrors[pixelIdx].g = valG - (outG * 257);

    // Blue Channel
    int32_t valB             = target.b + ditherErrors[pixelIdx].b;
    uint8_t outB             = (valB < 0) ? 0 : (valB > 65535 ? 255 : (valB >> 8));
    ditherErrors[pixelIdx].b = valB - (outB * 257);

    return CRGB(outR, outG, outB);
  }
};

#include <stdint.h>

typedef struct {
  uint16_t r;
  uint16_t g;
  uint16_t b;
} rgb16_t;

// A Rainbow-mapped LUT (simulating FastLED's curve)
// This curves the transitions to widen yellow and orange.
const uint8_t PROGMEM RAINBOW_LUT[] = {
  255, 255, 251, 247, 243, 239, 235, 231, 227, 223, 219, 215, 211, 207, 203, 199, 195, 191, 187, 183, 179, 175,
  171, 167, 163, 159, 155, 151, 147, 143, 139, 135, 131, 127, 123, 119, 115, 111, 107, 103, 99,  95,  91,  87,
  83,  79,  75,  71,  67,  63,  59,  55,  51,  47,  43,  39,  35,  31,  27,  23,  19,  15,  11,  7,   3,   0,
  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   3,   7,
  11,  15,  19,  23,  27,  31,  35,  39,  43,  47,  51,  55,  59,  63,  67,  71,  75,  79,  83,  87,  91,  95,
  99,  103, 107, 111, 115, 119, 123, 127, 131, 135, 139, 143, 147, 151, 155, 159, 163, 167, 171, 175, 179, 183,
  187, 191, 195, 199, 203, 207, 211, 215, 219, 223, 227, 231, 235, 239, 243, 247, 251, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};

/**
 * hsv2rgb_rainbow_16
 * @param h: 0-65535 (Hue)
 * @param s: 0-65535 (Saturation)
 * @param v: 0-65535 (Value/Brightness)
 */
inline CRGB16 hsv2rgb_rainbow_16(uint16_t h, uint16_t s, uint16_t v) {
  CRGB16 rgb;

  // 1. Calculate base rainbow color from LUT with linear interpolation
  // High byte is LUT index, low byte is the fraction between indices
  uint8_t offset = h >> 8;
  uint8_t fract  = h & 0xFF;

  auto get_rainbow_channel = [&](uint8_t shift) {
    uint8_t  idx = offset + shift;
    uint32_t a   = RAINBOW_LUT[idx];
    uint32_t b   = RAINBOW_LUT[(uint8_t)(idx + 1)];
    // Linear interpolation: a + (b - a) * fract / 256
    // Result is 0-255, scaled to 0-65535 for precision
    uint32_t res8 = a + (((b - a) * fract) >> 8);
    return (uint16_t)(res8 << 8 | res8);
  };

  // FastLED Rainbow offsets: Red is 0, Green is 85 (1/3), Blue is 170 (2/3)
  // Note: Adjusting these shifts changes how the colors distribute.
  uint16_t r_pure = get_rainbow_channel(0);
  uint16_t g_pure = get_rainbow_channel(85);
  uint16_t b_pure = get_rainbow_channel(170);

  // 2. Apply Saturation
  // Saturation logic: color = color * s + (max_val * (1-s))
  // We use 32-bit math to avoid overflow before shifting
  uint32_t sat_inv = 65535 - s;
  uint16_t r_sat   = (uint16_t)(((uint32_t)r_pure * s + (65535UL * sat_inv)) >> 16);
  uint16_t g_sat   = (uint16_t)(((uint32_t)g_pure * s + (65535UL * sat_inv)) >> 16);
  uint16_t b_sat   = (uint16_t)(((uint32_t)b_pure * s + (65535UL * sat_inv)) >> 16);

  // 3. Apply Value (Brightness)
  // color = (color * v) / 65535
  rgb.r = (uint16_t)(((uint32_t)r_sat * v) >> 16);
  rgb.g = (uint16_t)(((uint32_t)g_sat * v) >> 16);
  rgb.b = (uint16_t)(((uint32_t)b_sat * v) >> 16);

  return rgb;
}

// 1/4 Wave Sine Table (0 to 90 degrees), 256 entries.
// Values scaled to 0-65535.
const uint16_t sinTableI16[257] = {
  0,     402,   804,   1206,  1607,  2009,  2410,  2811,  3211,  3611,  4011,  4410,  4809,  5207,  5605,  6002,
  6398,  6794,  7189,  7583,  7977,  8369,  8761,  9152,  9542,  9931,  10319, 10706, 11092, 11477, 11861, 12244,
  12626, 13007, 13386, 13765, 14142, 14517, 14892, 15265, 15637, 16007, 16376, 16744, 17110, 17475, 17838, 18200,
  18560, 18918, 19275, 19630, 19983, 20335, 20685, 21033, 21379, 21724, 22066, 22407, 22746, 23083, 23418, 23751,
  24082, 24411, 24738, 25063, 25386, 25707, 26026, 26343, 26657, 26970, 27280, 27589, 27895, 28199, 28501, 28800,
  29098, 29393, 29686, 29977, 30265, 30551, 30835, 31116, 31395, 31671, 31945, 32216, 32485, 32751, 33015, 33276,
  33535, 33791, 34044, 34295, 34543, 34789, 35032, 35272, 35510, 35745, 35977, 36207, 36434, 36658, 36880, 37099,
  37315, 37529, 37740, 37948, 38154, 38357, 38557, 38755, 38950, 39142, 39332, 39519, 39703, 39885, 40064, 40240,
  40414, 40585, 40753, 40919, 41081, 41241, 41398, 41553, 41705, 41854, 42000, 42144, 42285, 42423, 42558, 42691,
  42821, 42948, 43072, 43194, 43312, 43428, 43541, 43651, 43759, 43863, 43965, 44064, 44160, 44254, 44344, 44432,
  44517, 44599, 44679, 44755, 44829, 44900, 44969, 45034, 45097, 45157, 45214, 45268, 45319, 45368, 45414, 45457,
  45497, 45534, 45569, 45601, 45630, 45656, 45679, 45700, 45718, 45733, 45745, 45755, 45762, 45766, 45767, 45766,
  45762, 45755, 45745, 45733, 45718, 45700, 45679, 45656, 45630, 45601, 45569, 45534, 45497, 45457, 45414, 45368,
  45319, 45268, 45214, 45157, 45097, 45034, 44969, 44900, 44829, 44755, 44679, 44599, 44517, 44432, 44344, 44254,
  44160, 44064, 43965, 43863, 43759, 43651, 43541, 43428, 43312, 43194, 43072, 42948, 42821, 42691, 42558, 42423,
  42285, 42144, 42000, 41854, 41705, 41553, 41398, 41241, 41081, 40919, 40753, 40585, 40414, 40240, 40064, 39885};

// Fast helper to get S-curve (sin^2) value for a 0-255 phase
// Returns 0-65535
inline uint32_t get_smooth_wave(uint16_t phase) {
  // phase is 0..1023 (covering 360 degrees)
  // We treat 0..255 as 0..90 degrees
  uint8_t quadrant = (phase >> 8) & 0x03;
  uint8_t index    = phase & 0xFF;

  uint32_t val;
  if (quadrant == 0)
    val = sinTableI16[index]; // 0 to 90
  else if (quadrant == 1)
    val = sinTableI16[255 - index]; // 90 to 180
  else
    val = 0; // The "off" part of the color wave

  // Squaring the result (val^2) creates the sin^2 "Fat" curve
  // and ensures C1 continuity (smooth derivative)
  return (val * val) >> 15;
}

inline CRGB16 hsv2rgb_ultra_smooth(uint16_t h, uint16_t s, uint16_t v) {
  CRGB16 rgb;

  // 1. RAINBOW HUE MAPPING (Widening Yellow/Orange)
  // Instead of a linear 0-65535, we warp the hue input.
  // We want the Red-Yellow-Green section to take up ~50% of the space.
  uint32_t warpedH;
  if (h < 32768) {
    // Red to Green (stretched)
    warpedH = (h * 3) >> 2; // Slow down the transition here
  }
  else {
    // Green to Blue to Red
    warpedH = 24576 + ((uint32_t)(h - 32768) * 5 >> 2);
  }

  // 2. GENERATE SMOOTH WAVES
  // We use a 10-bit phase (0-1023) for the smooth wave function
  uint16_t h10 = (warpedH >> 6) & 0x3FF;

  uint32_t r_wave = get_smooth_wave((h10 + 341) % 1024); // Offset for Red
  uint32_t g_wave = get_smooth_wave(h10);                // Offset for Green
  uint32_t b_wave = get_smooth_wave((h10 + 682) % 1024); // Offset for Blue

  // 3. APPLY SATURATION & VALUE (Same 16-bit logic)
  auto apply_sv = [&](uint32_t wave) {
    // Saturation: blend between "white" (65535) and the wave color
    uint32_t saturated = ((wave * s) + (65535UL * (65535 - s))) >> 16;
    // Value: overall brightness
    return (uint16_t)((saturated * v) >> 16);
  };

  rgb.r = apply_sv(r_wave);
  rgb.g = apply_sv(g_wave);
  rgb.b = apply_sv(b_wave);

  return rgb;
}

// Cosine S-Curve LUT (0-255 in, 0-255 out)
// This "slows down" the transition near the LUT points.
const uint8_t S_CURVE_LUT[256] = {
  0,   0,   0,   0,   1,   1,   1,   2,   2,   3,   4,   5,   5,   6,   7,   9,   10,  11,  12,  14,  15,  17,
  18,  20,  21,  23,  25,  27,  29,  31,  33,  35,  37,  40,  42,  44,  47,  49,  52,  54,  57,  59,  62,  65,
  67,  70,  73,  76,  79,  82,  85,  88,  90,  93,  96,  99,  102, 105, 108, 111, 114, 117, 120, 123, 126, 129,
  132, 135, 138, 141, 144, 147, 150, 153, 156, 159, 162, 165, 167, 170, 173, 176, 179, 182, 185, 188, 191, 193,
  196, 198, 201, 204, 206, 209, 211, 213, 216, 218, 220, 222, 224, 226, 228, 230, 232, 234, 235, 237, 238, 240,
  241, 243, 244, 245, 246, 248, 249, 250, 250, 251, 252, 253, 253, 254, 254, 254, 255, 255};

inline CRGB16 hsv2rgb_pro(uint16_t h, uint16_t s, uint16_t v) {
  CRGB16 rgb;

  // High byte: LUT index, Low byte: fraction for interpolation
  uint8_t offset = h >> 8;
  uint8_t fract  = h & 0xFF;

  // Apply the S-Curve to the fraction to make transitions $C^1$ continuous
  uint32_t smooth_f = S_CURVE_LUT[fract];

  auto get_channel = [&](uint8_t shift) {
    uint8_t  idx = offset + shift;
    uint32_t a   = RAINBOW_LUT[idx];
    uint32_t b   = RAINBOW_LUT[(uint8_t)(idx + 1)];

    // Use smooth_f instead of the linear fract
    uint32_t res8 = a + (((b - a) * smooth_f) >> 8);
    return (uint16_t)(res8 << 8 | res8);
  };

  uint16_t r_p = get_channel(0);
  uint16_t g_p = get_channel(85);
  uint16_t b_p = get_channel(170);

  // Apply Saturation (S) and Value (V)
  // Same high-precision 16-bit logic as before
  uint32_t sat_inv  = 65535 - s;
  auto     finalize = [&](uint32_t pure) {
    uint32_t sat = ((pure * s) + (65535UL * sat_inv)) >> 16;
    return (uint16_t)((sat * v) >> 16);
  };

  rgb.r = finalize(r_p);
  rgb.g = finalize(g_p);
  rgb.b = finalize(b_p);

  return rgb;
}

/** * CONSTANT ENERGY RAINBOW LUT
 * Designed so that at any index 'i',
 * LUT[i] + LUT[i+85] + LUT[i+170] ≈ 255.
 * This prevents the "brightness spikes" at Yellow, Cyan, and Magenta.
 */
const uint8_t CONST_BRIGHT_LUT[256] = {
  255, 252, 249, 245, 242, 238, 235, 231, 227, 224, 220, 216, 212, 208, 204, 200, 196, 192, 188, 184, 180, 175,
  171, 167, 162, 158, 154, 149, 145, 141, 136, 132, 128, 123, 119, 115, 110, 106, 102, 98,  94,  89,  85,  81,
  77,  73,  69,  65,  61,  57,  53,  49,  45,  41,  38,  34,  31,  27,  24,  21,  18,  15,  12,  9,   6,   4,
  2,   1,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
  0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   1,   2,
  4,   6,   9,   12,  15,  18,  21,  24,  27,  31,  34,  38,  41,  45,  49,  53,  57,  61,  65,  69,  73,  77,
  81,  85,  89,  94,  98,  102, 106, 110, 115, 119, 123, 128, 132, 136, 141, 145, 149, 154, 158, 162, 167, 171,
  175, 180, 184, 188, 192, 196, 200, 204, 208, 212, 216, 220, 224, 227, 231, 235, 238, 242, 245, 249, 252, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
  255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};

inline CRGB16 hsv2rgb_perfect(uint16_t h, uint16_t s, uint16_t v) {
  CRGB16 rgb;

  // Split 16-bit Hue into LUT index and fraction
  uint8_t offset = h >> 8;
  uint8_t fract  = h & 0xFF;

  // Apply S-Curve to the fraction for smooth derivative transitions
  uint32_t smooth_f = S_CURVE_LUT[fract];

  auto get_balanced_channel = [&](uint8_t shift) {
    uint8_t  idx = offset + shift;
    uint32_t a   = CONST_BRIGHT_LUT[idx];
    uint32_t b   = CONST_BRIGHT_LUT[(uint8_t)(idx + 1)];

    // Interpolate using the smoothed fraction
    uint32_t res8 = a + (((b - a) * smooth_f) >> 8);

    // Scale to 16-bit for your dithering engine
    return (uint16_t)(res8 << 8 | res8);
  };

  // Calculate R,G,B with Rainbow offsets
  uint16_t r_p = get_balanced_channel(0);
  uint16_t g_p = get_balanced_channel(85);
  uint16_t b_p = get_balanced_channel(170);

  // Apply Saturation (S) and Value (Brightness - V)
  uint32_t sat_inv  = 65535 - s;
  auto     finalize = [&](uint32_t pure) {
    // Saturation logic: blend with white (65535)
    uint32_t sat = ((pure * s) + (65535UL * sat_inv)) >> 16;
    // Value logic: overall scaling
    return (uint16_t)((sat * v) >> 16);
  };

  rgb.r = finalize(r_p);
  rgb.g = finalize(g_p);
  rgb.b = finalize(b_p);

  return rgb;
}

// Cubic Smoothstep: 0-16383 input -> 0-65535 output
// Provides zero-acceleration at the start and end of every ramp.
static inline uint32_t smooth_ramp(uint32_t fract, uint32_t range) {
  // Normalize to 0...1.0 in fixed point (16-bit)
  uint32_t t  = (fract << 16) / range;
  uint32_t t2 = (t * t) >> 16;
  // Result = t^2 * (3 - 2t)
  return (t2 * (196608 - (t << 1))) >> 16;
}

inline CRGB16 hsv2rgb_rainbow_smooth(uint16_t h, uint16_t s, uint16_t v) {
  uint32_t r16 = 0, g16 = 0, b16 = 0;

  // FastLED Rainbow Spacing (mapped to 0-65535):
  // 0     -> 16384 : Red to Yellow (R=65k, G 0->65k)
  // 16384 -> 24576 : Yellow to Green (G=65k, R 65k->0)
  // 24576 -> 40960 : Green to Blue (G 65k->0, B 0->65k)
  // 40960 -> 65535 : Blue to Red (B 65k->0, R 0->65k)

  if (h < 16384) { // Segment 1: Red -> Yellow
    r16 = 65535;
    g16 = smooth_ramp(h, 16384);
  }
  else if (h < 24576) { // Segment 2: Yellow -> Green
    g16 = 65535;
    r16 = 65535 - smooth_ramp(h - 16384, 8192);
  }
  else if (h < 40960) { // Segment 3: Green -> Blue
    g16 = 65535 - smooth_ramp(h - 24576, 16384);
    b16 = smooth_ramp(h - 24576, 16384);
  }
  else { // Segment 4: Blue -> Red
    b16 = 65535 - smooth_ramp(h - 40960, 24575);
    r16 = smooth_ramp(h - 40960, 24575);
  }

  // Apply Saturation (S) and Value (V)
  // We use uint64_t for intermediate math to absolutely prevent overflow
  uint32_t sat_inv  = 65535 - s;
  auto     apply_sv = [&](uint32_t channel) {
    uint32_t saturated = ((channel * (uint32_t)s) + (65535UL * sat_inv)) >> 16;
    return (uint16_t)((saturated * (uint32_t)v) >> 16);
  };

  return {apply_sv(r16), apply_sv(g16), apply_sv(b16)};
}

inline CRGB16 hsv2rgb_rainbow_moje(uint16_t h, uint16_t s, uint16_t v) {
  uint32_t r16 = 0, g16 = 0, b16 = 0;

  // FastLED Rainbow Spacing (mapped to 0-65535):
  // 0     -> 16384 : Red to Yellow (R=65k, G 0->65k)
  // 16384 -> 24576 : Yellow to Green (G=65k, R 65k->0)
  // 24576 -> 40960 : Green to Blue (G 65k->0, B 0->65k)
  // 40960 -> 65535 : Blue to Red (B 65k->0, R 0->65k)

  if (h < 16384) { // Segment 1: Red -> Yellow
    r16 = 65535;
    g16 = smooth_ramp(h, 16384);
  }
  else if (h < 24576) { // Segment 2: Yellow -> Green
    g16 = 65535;
    r16 = 65535 - smooth_ramp(h - 16384, 8192);
  }
  else if (h < 40960) { // Segment 3: Green -> Blue
    g16 = 65535 - smooth_ramp(h - 24576, 16384);
    b16 = smooth_ramp(h - 24576, 16384);
  }
  else { // Segment 4: Blue -> Red
    b16 = 65535 - smooth_ramp(h - 40960, 24575);
    r16 = smooth_ramp(h - 40960, 24575);
  }

  uint32_t sum = r16 + g16 + b16;
  // Normalize colors so sum is always 65535 (if sum > 0)
  if (sum > 0) {
    r16 = (r16 * 65535) / sum;
    g16 = (g16 * 65535) / sum;
    b16 = (b16 * 65535) / sum;
  }

  // Apply Saturation (S) and Value (V)
  // We use uint64_t for intermediate math to absolutely prevent overflow
  uint32_t sat_inv  = 65535 - s;
  auto     apply_sv = [&](uint32_t channel) {
    uint32_t saturated = ((channel * (uint32_t)s) + (65535UL * sat_inv)) >> 16;
    return (uint16_t)((saturated * (uint32_t)v) >> 16);
  };

  // uint16_t r_final = apply_sv(r16);
  // uint16_t g_final = apply_sv(g16);
  // uint16_t b_final = apply_sv(b16);
  // uint32_t sum = r_final + g_final + b_final;

  return {apply_sv(r16), apply_sv(g16), apply_sv(b16)};
}

// MOJE HSV2RGB TUTAJ O ---------------------------------------------------------------------------------------------------------------

// app.cfg.load dawcio2
// app.cfg.load dawcio3
// app.cfg.load dawcio4

// led.correction.r=125; led.correction.g=200; led.correction.b=255;
// led.correction.r=125; led.correction.g=170; led.correction.b=255;
// led.correction.r=115; led.correction.g=170; led.correction.b=255;
// led.correction.r=100; led.correction.g=170; led.correction.b=255;
// // bez przesady ale lol
// led.correction.r=80; led.correction.g=170; led.correction.b=255;

// led.hsv.1red2yellow 18384; led.hsv.3green2blue 14384;
// led.hsv.1red2yellow 21384; led.hsv.3green2blue 11384;
// led.hsv.1red2yellow 16384; led.hsv.2yellow2green 8192; led.hsv.3green2blue 16384; led.hsv.4blue2red 24575;
// led.hsv.1red2yellow 22384; led.hsv.2yellow2green 2192; led.hsv.3green2blue 16384; led.hsv.4blue2red 24575;
// led.hsv.1red2yellow 24384; led.hsv.2yellow2green 2192; led.hsv.3green2blue 10384; led.hsv.4blue2red 30575;
// led.hsv.1red2yellow 24384; led.hsv.2yellow2green 4192; led.hsv.3green2blue 8384; led.hsv.4blue2red 30575;
// led.hsv.1red2yellow 22384; led.hsv.2yellow2green 8192; led.hsv.3green2blue 8384; led.hsv.4blue2red 28575;
// led.hsv.1red2yellow 18384; led.hsv.2yellow2green 8192; led.hsv.3green2blue 8384; led.hsv.4blue2red 32575;
// led.hsv.1red2yellow 14384; led.hsv.2yellow2green 8192; led.hsv.3green2blue 16384; led.hsv.4blue2red 32575;
// led.hsv.1red2yellow 14384; led.hsv.2yellow2green 11192; led.hsv.3green2blue 13384; led.hsv.4blue2red 32575;
// led.hsv.1red2yellow 18384; led.hsv.2yellow2green 11192; led.hsv.3green2blue 13384; led.hsv.4blue2red 28575;
// led.hsv.1red2yellow 22384; led.hsv.2yellow2green 11192; led.hsv.3green2blue 13384; led.hsv.4blue2red 24575;
// led.hsv.1red2yellow 22384; led.hsv.2yellow2green 11192; led.hsv.3green2blue 10384; led.hsv.4blue2red 27575;
// led.hsv.1red2yellow 22384; led.hsv.2yellow2green 8192; led.hsv.3green2blue 10384; led.hsv.4blue2red 30575;


// --- Dawcio HSV2RGB color segment points (defaults) ---
inline uint16_t hsv2rgbdawcio_1red2yellow   = 16384;
inline uint16_t hsv2rgbdawcio_2yellow2green = 3192;
inline uint16_t hsv2rgbdawcio_3green2blue   = 16384;
inline uint16_t hsv2rgbdawcio_4blue2red     = 24575;

inline CRGB16 hsv2rgb_dawcio(uint16_t h, uint16_t s, uint16_t v) {
  uint32_t r16 = 0, g16 = 0, b16 = 0;

  // Customizable Rainbow Spacing (mapped to 0-65535):
  // 0     -> hsv2rgbdawcio_range_red2yellow : Red to Yellow (R=65k, G 0->65k)
  // ...

  if (h < hsv2rgbdawcio_1red2yellow) { // Segment 1: Red -> Yellow
    r16 = 65535;
    g16 = smooth_ramp(h, hsv2rgbdawcio_1red2yellow);
  }
  else if (h < hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green) { // Segment 2: Yellow -> Green
    g16 = 65535;
    r16 = 65535 - smooth_ramp(h - hsv2rgbdawcio_1red2yellow, hsv2rgbdawcio_2yellow2green);
  }
  else if (h < hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green +
                 hsv2rgbdawcio_3green2blue) { // Segment 3: Green -> Blue
    g16 = 65535 - smooth_ramp(h - (hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green), hsv2rgbdawcio_3green2blue);
    b16 = smooth_ramp(h - (hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green), hsv2rgbdawcio_3green2blue);
  }
  else { // Segment 4: Blue -> Red
    b16 = 65535 - smooth_ramp(h - (hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green + hsv2rgbdawcio_3green2blue),
                              hsv2rgbdawcio_4blue2red);
    r16 = smooth_ramp(h - (hsv2rgbdawcio_1red2yellow + hsv2rgbdawcio_2yellow2green + hsv2rgbdawcio_3green2blue),
                      hsv2rgbdawcio_4blue2red);
  }

  uint32_t sum = r16 + g16 + b16;
  // Normalize colors so sum is always 65535 (if sum > 0)
  if (sum > 0) {
    r16 = (r16 * 65535) / sum;
    g16 = (g16 * 65535) / sum;
    b16 = (b16 * 65535) / sum;
  }

  // Apply Saturation (S) and Value (V)
  // We use uint64_t for intermediate math to absolutely prevent overflow
  uint32_t sat_inv  = 65535 - s;
  auto     apply_sv = [&](uint32_t channel) {
    uint32_t saturated = ((channel * (uint32_t)s) + (65535UL * sat_inv)) >> 16;
    return (uint16_t)((saturated * (uint32_t)v) >> 16);
  };

  return {apply_sv(r16), apply_sv(g16), apply_sv(b16)};
}