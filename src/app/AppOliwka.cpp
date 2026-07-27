#include "AppOliwka.h"
#include <LedMath.h>

#include "tasks/taskAnimation.hpp"
#include "tasks/taskConsole.hpp"
#include "tasks/taskLeds.hpp"
#include "tasks/taskMicHandler.hpp"
#include "tasks/taskTasklist.hpp"

// #include <driver/i2s.h>


Bounds2D globalBounds2D;

AppOliwka::AppOliwka() : App() {
}

//-- SETUP -----------------------------------------------------------------------
void AppOliwka::setup() {
  App::setup(); // This already initializes serial!

  logInfo("OliwciaApp setup started:");

  APP_SETUP_FEATURE(setupLeds(), "LED driver...", nullptr);
  APP_SETUP_FEATURE(setupEffects(), "Effects...", nullptr);
  // APP_SETUP_FEATURE(setupMic(), "Microphone...", nullptr);
  APP_SETUP_FEATURE(setupTasks(), "Starting Tasks...", nullptr, false);

  SerialPrintf(ConsoleColor::BrightBlack,
               "================================================================================\n");
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Oliwcia Serduszko :3uwu");
  SerialPrintf({ConsoleColor::BrightWhite}, " Have fun! ^^\n");
}

bool AppOliwka::setupConsole() {
  App::setupConsole();

  // Built-in bindings
  console.addBind(" ", "pause");              // Pause/Resume animation
  console.addBind("-", "anim.fps-=5");        // Decrement FPS
  console.addBind("=", "anim.fps+=5");        // Increment FPS
  console.addBind("[", "led.brightness-=10"); // Decrease brightness
  console.addBind("]", "led.brightness+=10"); // Increase brightness
  console.addBind(",", "led.brightness-=1");  // Decrease brightness
  console.addBind(".", "led.brightness+=1");  // Increase brightness
  console.addBind("/", "preview");            // Show LED preview
  console.addBind("\\", "tasks");             // Show tasklist
  console.addBind("R", "play rainbow; fx.scale=1.00; fx.speed=0.25; led.mirrored=0");
  console.addBind("E", "play rainbow; fx.scale=0.25; fx.speed=-0.25; led.mirrored=1; fx._hue=999999");
  console.addBind("W", "play rainbow; fx.scale=0.01; fx.speed=0.10; led.mirrored=1");
  console.addBind("C", "play cylon; led.mirrored=0");
  console.addBind("V", "play cylon; led.mirrored=1");
  console.addBind("F", "play fillrect2d; led.mirrored=0");
  console.addBind("S", "play solid");
  console.addBind("H", "play bpm");
  console.addBind("A", "play solidhsv");
  console.addBind("D", "play solidpulsing");
  console.addBind("I", "play solidwhite");
  console.addBind("T", "play rainbow2d; led.mirrored=0");
  // System general
  console.addFunction(
    "tasks",
    [this]() {
      SerialPrint("\n");
      SerialCursorReserveEmptyLines(taskMgr.getTaskCount() + 2);
      // delay(1000);
      setFlags(APP_FLAG_MIRRORED);
      SerialPrintFlags<AppOliwka>(*this);
      taskMgr.PrintStatsNew();
    },
    "Display tasks and stats");

  console.addFunction(
    "test.gamma",
    [this]() {
      uint16_t min  = 0;
      uint16_t max  = 65535;
      uint16_t step = 4096;
      SerialPrintf("powf(float<0-1>, GAMMA):\n");
      for (int i = min; i <= max; i += step) {
        float percent = (float)i / 65535.0f;
        float out     = powf(percent, GAMMA);
        SerialPrintf("  (%3.1f%% -> %3.1f%%)  \n", percent * 100.0f, out * 100.0f);
      }

      for (int i = min; i <= max; i += step) {
        uint16_t in         = (uint16_t)i;
        uint16_t out        = renderer.applyGamma(in);
        float    percent    = (float)in / 65535.0f;
        float    percentOut = (float)out / 65535.0f;
        SerialPrintf("  (%3.1f%% -> %3.1f%%)  (%5d -> %5d))\n", percent * 100.0f, percentOut * 100.0f, in, out);
      }
    },
    "Display tasks and stats");

  console.addFunction(
    "preview.pixel",
    [this]() {
      uint32_t length = renderer.getPhysicalLength();
      // Use getLogicalPixel to see the linear color before gamma correction
      CRGB16 color16 = renderer.getPhysicalPixel(0);
      // Downsample to 8-bit for console display
      uint8_t r = color16.r >> 8;
      uint8_t g = color16.g >> 8;
      uint8_t b = color16.b >> 8;

      CHSV hsv = rgb2hsv_approximate(CRGB(r, g, b));
      // Use TrueColor (24-bit) for better color resolution
      if (r == 0 && g == 0 && b == 0) {
        // Show a faint dot for off LEDs
        SerialPrintf("\033[90m·\033[0m ");
      }
      else {
        // Format: ESC[48;2;r;g;bm  ESC[0m (Background color with spaces)
        SerialPrintf("\033[48;2;%d;%d;%dm  \033[0m ", r, g, b);
      }
      // SerialPrint("\n");
      SerialPrintf("RGB16(%5d, %5d, %5d)      ", color16.r, color16.g, color16.b);
      SerialPrintf("R+G+B=%3.0f%%   ", ((uint32_t)r + (uint32_t)g + (uint32_t)b) / 765.0f * 100.0f);
      // SerialPrintf("RGB(%3d, %3d, %3d)      HSV(%3d, %3d, %3d)\n", r, g, b, hsv.hue, hsv.saturation, hsv.value);
      SerialPrintf("RGB(%3.0f%%, %3.0f%%, %3.0f%%)   HSV(%3.0f%%, %3.0f%%, %3.0f%%)\n", r / 2.55f, g / 2.55f, b / 2.55f,
                   hsv.hue / 2.55f, hsv.saturation / 2.55f, hsv.value / 2.55f);
    },
    "Display presise RGB/HSV value of specific LED (LED 0)");

  console.addVar("anim.fps", &FPS, "Animation frames per second", nullptr, 1, 1000, [this]() {
    if (taskAnimation) {
      taskAnimation->setFrequency(FPS, true);
    }
  });
  console.addVar("led.brightness", &BRIGHTNESS, "LED brightness", "led_bright", 0, 255);
  console.addVar("led.mirrored", &MIRRORED, "LED mirrored");
  console.addVar("led.flipped", &FLIPPED, "LED flipped");
  console.addVar("b", &BRIGHTNESS, "LED brightness (alias)", nullptr, 0, 255);
  console.addVar("hue", &HUE, "Current hue value");

  console.addVar("led.correction.r", &CORRECTION.r, "Color correction - Red", "led_corr_r", 0, 255, [this]() {
    renderer.setCorrection(CORRECTION);
  });
  console.addVar("led.correction.g", &CORRECTION.g, "Color correction - Green", "led_corr_g", 0, 255, [this]() {
    renderer.setCorrection(CORRECTION);
  });
  console.addVar("led.correction.b", &CORRECTION.b, "Color correction - Blue", "led_corr_b", 0, 255, [this]() {
    renderer.setCorrection(CORRECTION);
  });

  console.addVar("led.hsv.1red2yellow", &hsv2rgbdawcio_1red2yellow, "HSV2RGB dawcio - Red to Yellow (def. 16384) (motherfuckers add up to 65535)", "hsvdav_1", 0, 65535, [this]() {
    renderer.setCorrection(CORRECTION);
  });
  console.addVar("led.hsv.2yellow2green", &hsv2rgbdawcio_2yellow2green, "HSV2RGB dawcio - Yellow to Green (def. 8192)", "hsvdav_2", 0, 65535, [this]() {
    renderer.setCorrection(CORRECTION);
  });
  console.addVar("led.hsv.3green2blue", &hsv2rgbdawcio_3green2blue, "HSV2RGB dawcio - Green to Blue (def. 16384)", "hsvdav_3", 0, 65535, [this]() {
    renderer.setCorrection(CORRECTION);
  });
  console.addVar("led.hsv.4blue2red", &hsv2rgbdawcio_4blue2red, "HSV2RGB dawcio - Blue to Red (def. 24575)", "hsvdav_4", 0, 65535, [this]() {
    renderer.setCorrection(CORRECTION);
  });

  // 2D mapping configuration
  console.addVar("led.2d.bounds.minX", &globalBounds2D.minX, "2D bounds minimum X", "2d_minx");
  console.addVar("led.2d.bounds.maxX", &globalBounds2D.maxX, "2D bounds maximum X", "2d_maxx");
  console.addVar("led.2d.bounds.minY", &globalBounds2D.minY, "2D bounds minimum Y", "2d_miny");
  console.addVar("led.2d.bounds.maxY", &globalBounds2D.maxY, "2D bounds maximum Y", "2d_maxy");

  console.addVar("led.2d.ssRadius", &ssRadius, "Subpixel offset radius", "2d_ssrad", 0, 32000, [this]() {
    // Rebuild virtual map when ssRadius changes
    virtualCoordMap = buildVirtualMap(renderer.getPhysicalLength(), 16, ssRadius);
    renderer.getLayer().set2dMap(&virtualCoordMap);
  });

  console.addFunctionWithParams(
    "led.2d.bounds.reset",
    [this](const std::vector<String>& args) {
      int32_t margin = args[0].toInt();
      if (margin < 0) margin = 0;
      if (margin > 10000) margin = 10000;
      globalBounds2D.computeFromHeartCoords(margin);
      SerialPrintf("Bounds reset with margin=%d: X[%d..%d] Y[%d..%d]\n", margin, globalBounds2D.minX,
                   globalBounds2D.maxX, globalBounds2D.minY, globalBounds2D.maxY);
    },
    {{"margin", "2000"}}, "Recalculate 2D bounds with specified margin");


  console.addFunctionWithParams(
    "led.cutoff",
    [this](const std::vector<String>& args) {
      int val = args[0].toInt();
      renderer.setBlackCutoff(val);
      SerialPrintf("Black cutoff set to %d\n", val);
    },
    {{"value", "8"}}, "Set black cutoff threshold (0-65535)");

  console.addFunctionWithParams(
    "led.gamma",
    [this](const std::vector<String>& args) {
      float g = args[0].toFloat();
      renderer.setGamma(g);
      SerialPrintf("Gamma set to %.2f\n", g);
    },
    {{"value", "2.0"}}, "Set Gamma correction value");

  // Add function with parameters

  console.addFunctionWithParams(
    "tasks",
    [this](const std::vector<String>& args) {
      taskMgr.PrintStatsNew();
    },
    {}, "Display tasks and stats");

  console.addFunctionWithParams(
    "fade",
    [this](const std::vector<String>& args) {
      int targetBrightness = args[0].toInt();
      int duration         = args[1].toInt();

      // Dynamic steps: 100 steps per second (10ms per step)
      int stepDelay = 10;
      int steps     = duration / stepDelay;
      if (steps < 1) steps = 1;

      int startBrightness = BRIGHTNESS;

      for (int i = 0; i <= steps; i++) {
        float t = (float)i / (float)steps;
        // Use LedMath::easeInOut which returns 0-65535, convert to float 0-1
        float easedT = (float)LedMath::easeInOut(t) / 65535.0f;

        BRIGHTNESS = startBrightness + (int)((targetBrightness - startBrightness) * easedT);
        delay(stepDelay);
      }
      BRIGHTNESS = targetBrightness;

      logSuccess("Faded to brightness=%d over %dms (%d steps)", targetBrightness, duration, steps);
    },
    {
      {"brightness", ""}, // Required
      {"time", "600"}     // Optional with default 600ms
    },
    "Fade to brightness over duration");

  // Add preview command to show current LED colors
  console.addFunction(
    "preview",
    [this]() {
      for (int i = 0; i < renderer.getPhysicalLength(); i++) {
        // Use getLogicalPixel to see the linear color before gamma correction
        CRGB16 color16 = renderer.getLogicalPixel(i);
        // Downsample to 8-bit for console display
        uint8_t r = color16.r >> 8;
        uint8_t g = color16.g >> 8;
        uint8_t b = color16.b >> 8;

        // Use TrueColor (24-bit) for better color resolution
        if (r == 0 && g == 0 && b == 0) {
          // Show a faint dot for off LEDs so we can see the position
          SerialPrintf("\033[90m·\033[0m ");
        }
        else {
          // Format: ESC[48;2;r;g;bm  ESC[0m (Background color with spaces)
          SerialPrintf("\033[48;2;%d;%d;%dm  \033[0m", r, g, b);
        }
      }
      SerialPrint("\n");
    },
    "Display current LED colors");

  console.addFunction(
    "pause",
    [this]() {
      if (taskAnimation->getRunning()) {
        taskAnimation->setRunning(false);
        SerialPrintf(ConsoleColor::BrightGreen, "Animation task paused\n");
      }
      else {
        taskAnimation->setRunning(true);
        SerialPrintf(ConsoleColor::BrightGreen, "Animation task resumed\n");
      }
    },
    "Pauses or resumes animation (switch)");

  console.addFunction(
    "anim.play",
    [this]() {
      taskAnimation->setRunning(true);
      SerialPrintf(ConsoleColor::BrightGreen, "Animation task resumed\n");
    },
    "Resume the animation task");

  console.addFunctionWithParams(
    "play",
    [this](const std::vector<String>& args) {
      setEffect(args[0]);
    },
    {{"name", ""}}, "Play an effect by name");

  console.setupCommandsSort();

  return true;
}


bool AppOliwka::setupTasks() {
  taskArduinoLoop = taskMgr.createTaskManagedBySystem("_loopTask");
  taskConsole     = taskMgr.createTask("Console", 0, 8, taskFuncConsole, 30, 4096);
  taskTasklist    = taskMgr.createTask("Tasklist", 0, 10, taskFuncTasklist, 1, 2048, true);
  // taskMicHandler  = taskMgr.createTask("MicHandler", 0, 13, taskFuncMicHandler, 0, 4096);
  taskAnimation = taskMgr.createTask("LED.Animation", 0, 2, taskFuncAnimation, FPS, 4096, true);
  taskLeds      = taskMgr.createTask("LED.Driver", 0, 2, taskFuncLeds, 0, 4096);

  return true;
}

bool AppOliwka::setupLeds() {
  FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setDither(0);
  FastLED.setBrightness(255);
  // FastLED.setCorrection(TypicalLEDStrip);
  // FastLED.setTemperature(Tungsten100W);

  // Configure renderer
  renderer.setCorrection(CORRECTION);
  renderer.setGamma(GAMMA);
  renderer.setBlackCutoff(8);

  // Setup 2D mapping
  globalBounds2D.computeFromHeartCoords(2000);
  virtualCoordMap = buildVirtualMap(renderer.getPhysicalLength(), 16, ssRadius);
  renderer.getLayer().set2dMap(&virtualCoordMap);

  return true;
}

bool AppOliwka::setupEffects() {
  // Register effects
  effects["cylon"]        = &effectCylon;
  effects["rainbow"]      = &effectRainbow;
  effects["fillrect2d"]   = &effectFillRect2D;
  effects["wave"]         = &effectWave;
  effects["pulse"]        = &effectPulse;
  effects["solid"]        = &effectSolid;
  effects["bpm"]          = &effectBpm;
  effects["solidwhite"]   = &effectSolidWhite;
  effects["solidhsv"]     = &effectSolidHsv;
  effects["solidpulsing"] = &effectSolidPulsing;
  effects["rainbow2d"]    = &effectRainbow2D;

  // Set default effect
  setEffect("cylon", true);

  return true;
}

bool AppOliwka::setupMic() {
  return false;
}

i2s_chan_handle_t mic_i2s_handle = NULL;

bool setupMic() {
  i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_PORT, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chan_cfg, NULL, &mic_i2s_handle) != ESP_OK) return false;

  i2s_std_config_t std_cfg = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(16000),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
    .gpio_cfg =
      {
        .mclk = I2S_GPIO_UNUSED,
        .bclk = (gpio_num_t)I2S_SCK,
        .ws   = (gpio_num_t)I2S_WS,
        .dout = I2S_GPIO_UNUSED,
        .din  = (gpio_num_t)I2S_SD,
        .invert_flags =
          {
            .mclk_inv = false,
            .bclk_inv = false,
            .ws_inv   = false,
          },
      },
  };
  std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;

  if (i2s_channel_init_std_mode(mic_i2s_handle, &std_cfg) != ESP_OK) return false;
  if (i2s_channel_enable(mic_i2s_handle) != ESP_OK) return false;

  return true;
}


//-- NORMAL FUNCCTIONS----------------------------------------------------------
void AppOliwka::setEffect(const String& name, bool silent) {
  if (effects.find(name) == effects.end()) {
    SerialPrintf(ConsoleColor::BrightRed, "Effect '%s' not found\n", name.c_str());
    return;
  }

  if (currentEffect) {
    currentEffect->stop();
    console.removeVarsByPrefix("fx.");
  }

  currentEffect = effects[name];
  currentEffect->registerParameters(console);

  // Load config for the new effect variables. TODO: Loading with prefix
  console.configLoad(console.currentProfile, true);

  currentEffect->start();
  if (!silent) {
    SerialPrintf(ConsoleColor::BrightGreen, "Effect changed to '%s'\n", name.c_str());
  }
}

void AppOliwka::setBrightnessClamped(bool enabledNew) {
  bool isEnabledNow = checkFlag(APP_FLAG_W_BRIGHTNESS_CLAMPED);
  setFlags(APP_FLAG_W_BRIGHTNESS_CLAMPED, enabledNew);

  if (isEnabledNow) {
    if (enabledNew) {
      lastBrightnessClampedMillis = millis();
    }
    else { // was clamped, now not clamped
      if (millis() - lastBrightnessClampedMillis > 1000) {
        clearFlags(APP_FLAG_W_BRIGHTNESS_CLAMPED);
        logInfo("Brightness clamping stopped (1000ms)");
      }
    }
  }
  else { // no clamping now
    if (enabledNew) {
      setFlags(APP_FLAG_W_BRIGHTNESS_CLAMPED);
      lastBrightnessClampedMillis = millis();
      logWarning("Brightness clamping detected!");
    }
  }
}


//-- LOOP, TASKS----------------------------------------------------------------
void AppOliwka::loop() {
  App::loop();
}
