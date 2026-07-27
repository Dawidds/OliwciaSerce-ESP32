#pragma once
#include <App.h>
#include <Config_All.h>
#include <FastLED.h>
#include <RenderPipeline.h>

#include <map>
#include <string>

#include "fx/Effect.h"
#include "fx/EffectCylon.h"
#include "fx/EffectFillRect2D.h"

#include "fx/EffectBpm.h"
#include "fx/EffectPulse.h"
#include "fx/EffectRainbow.h"
#include "fx/EffectSolid.h"
#include "fx/EffectSolidHsv.h"
#include "fx/EffectSolidPulsing.h"
#include "fx/EffectRainbow2D.h"
#include "fx/EffectSolidWhite.h"
#include "fx/EffectWave.h"

// using namespace fl;

// Microphone I2S
#include <driver/i2s_std.h>
#define I2S_SCK 2
#define I2S_WS 3
#define I2S_SD 4
#define I2S_PORT I2S_NUM_0

extern i2s_chan_handle_t mic_i2s_handle;

// Detection Settings
inline int32_t  CLAP_THRESHOLD = 500000;
inline uint32_t DEBOUNCE_MS    = 150;
inline uint32_t last_clap_time = 0;

// Buffer config
#define SAMPLE_BLOCK_SIZE 128


enum AppOliwkaFlags : uint32_t {
  APP_FLAG_W_BRIGHTNESS_CLAMPED = (1 << 0),
  APP_FLAG_MIRRORED             = (1 << 1),
};


class AppOliwka : public App, public IFlaggable<AppOliwka> {
public:
  static constexpr FlagDescriptor possibleFlags[] = {
    {APP_FLAG_MIRRORED, FLAG_NORMAL, "MIRRORED"}, {APP_FLAG_W_BRIGHTNESS_CLAMPED, FLAG_WARNING, "BRIGHTNESS_CLAMPED"}};

  AppOliwka();

  void setup();
  void loop();

  RenderPipeline renderer;
    //  RGB16(28159, 22185,  4625)      R+G+B= 28%   RGB( 43%,  34%,   7%)   HSV( 20%,  74%,  96%)
    //  111, 87, 18
    //  (*255/111), (*255/87), (*255/18)
    //  255, 200, 41
    //  fx.color1.r=255; fx.color1.g=200; fx.color1.b=41;
    //  // color 2 assuming intensity of 70%:
    //  fx.color2.r=255*0.7; fx.color2.g=200*0.7; fx.color2.b=41*0.7;
    //  fx.color2.r=178; fx.color2.g=140; fx.color2.b=29;
    //  // lets try color2 as halfway mix of color1 and pink:
    //   fx.color2.r=(255+255)/2; fx.color2.g=(200+105)/2; fx.color2.b=(41+180)/2;
    //   fx.color2.r=255; fx.color2.g=152; fx.color2.b=110;
    //   // lets try color2 as 30% pink:
    //   fx.color2.r=255*0.3; fx.color2.g=105*0.3; fx.color2.b=180*0.3;
    //   fx.color2.r=100; fx.color2.g=31; fx.color2.b=54;
    //   // lets color2 be a little (20% more bright, and closer to red than pink):
    //   fx.color2.r=255; fx.color2.g=105*0.3*1.2; fx.color2.b=180*0.3*0.8;
    //   fx.color2.r=255; fx.color2.g=38; fx.color2.b=43;

  // Animation variables
  static constexpr int LED_PIN    = 1;
  static constexpr int NUM_LEDS   = 16;
  uint8_t              BRIGHTNESS = 255;
  CRGB                 CORRECTION = CRGB(215, 180, 255);
  float                GAMMA      = 2.8f;
  uint32_t             FPS        = 150;
  uint8_t              HUE        = 0;
  bool                 MIRRORED   = true;
  bool                 FLIPPED    = false;

  // 2D mapping
  std::vector<Point2d16> virtualCoordMap;
  int16_t                ssRadius = 3500;

  // Effect System
  Effect*                   currentEffect = nullptr;
  std::map<String, Effect*> effects;
  EffectCylon               effectCylon;
  EffectRainbow             effectRainbow;
  EffectFillRect2D          effectFillRect2D;
  EffectWave                effectWave;
  EffectPulse               effectPulse;
  EffectSolid               effectSolid;
  EffectBpm                 effectBpm;
  EffectSolidWhite          effectSolidWhite;
  EffectSolidHsv            effectSolidHsv;
  EffectSolidPulsing        effectSolidPulsing;
  EffectRainbow2D           effectRainbow2D;

  // LED array
  CRGB leds[NUM_LEDS];

  void setEffect(const String& name, bool silent = false);

  // System stability (??)
  void setBrightnessClamped(bool enabled = true);

protected:
  // Setup methods
  bool setupConsole() override;
  bool setupTasks();
  bool setupLeds();
  bool setupEffects();
  bool setupMic();

  // Tasks
  Task* taskArduinoLoop = nullptr;
  Task* taskTasklist    = nullptr;
  Task* taskConsole     = nullptr;
  Task* taskLeds        = nullptr; // Driver task (400Hz)
  Task* taskAnimation   = nullptr; // Animation task (100Hz)
  Task* taskMicHandler  = nullptr;

  // Temp
  uint32_t lastBrightnessClampedMillis = 0;
};

extern AppOliwka app;