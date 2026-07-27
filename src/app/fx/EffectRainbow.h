#pragma once
#include <FastLED.h>

#include "Effect.h"

class EffectRainbow : public Effect {
public:
  float   speed   = 1.0f;
  float   scale   = 1.0f; // Scale of the rainbow (1.0 = 1 full rainbow over the strip)
  uint8_t hsvType = 6;    // 0 = FastLED, 1 = Custom 16-bit (linear), 2 - 16bit with sine interp
  float   _hue    = 0.0f;

  const char* getName() override {
    return "rainbow";
  }

  void registerParameters(Console& console) override {
    console.addVar("fx.speed", &speed, "Rainbow speed", "rain_speed");
    console.addVar("fx.scale", &scale, "Rainbow scale (1.0 = full loop)", "rain_scale");
    console.addVar("fx.hsvType", &hsvType, "Rainbow HSV type (0-7 czy jakos tak)", "rain_type");
    console.addVar("fx._hue", &_hue);
  }

  void update(LedLayer& layer) override {
    int len = layer.size();

    // Calculate hue increment per pixel to achieve 'scale' loops over 'len' pixels
    // Total hue change = 255 * scale
    // Per pixel change = (255 * scale) / len
    float hueIncrement = (255.0f * scale) / (float)len;

    for (int i = 0; i < len; i++) {
      // Calculate hue for this pixel
      // We use float for the calculation to avoid accumulation errors, then cast to uint8_t
      float   pixelHueVal = (float)_hue + (i * hueIncrement);
      uint8_t pixelHue    = (uint8_t)pixelHueVal;

      if (hsvType == 0) {
        // FastLED HSV to RGB
        CRGB rgb;
        hsv2rgb_rainbow(CHSV(pixelHue, 255, 255), rgb);
        layer.setPixel(i, CRGB16(rgb));
      }
      else if (hsvType == 1) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_rainbow_16(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 2) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_ultra_smooth(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 3) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_pro(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 4) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_perfect(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 5) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_rainbow_smooth(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 6) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_rainbow_moje(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else if (hsvType == 7) {
        // Custom 16-bit HSV to RGB
        CRGB16 col = hsv2rgb_dawcio(pixelHue << 8, 65535, 65535);
        layer.setPixel(i, col);
      }
      else {
        layer.setPixel(i, CRGB16(CRGB(255, 255, 255))); // White for invalid type
      }
    }

    _hue += speed;
    // SerialPrintf("RGB: %d, %d, %d (sum: %d)\n", layer[0].r, layer[0].g, layer[0].b,
    //              layer[0].r + layer[0].g + layer[0].b);
  }
};
