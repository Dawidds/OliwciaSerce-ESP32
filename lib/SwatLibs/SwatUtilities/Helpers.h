#pragma once
#include <Arduino.h>
#include <Wire.h>

#include <string>
#include <vector>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
extern SemaphoreHandle_t serialMutex;
extern volatile uint8_t waitingForInput;

//--MATH HELPERS--------------------------------------------------------
template <typename T>
inline T sign(T val) {
  return (T(0) < val) - (val < T(0));
}

//--DEBUG HELPERS-------------------------------------------------------

//--STRING / CONSOLE HELPERS--------------------------------------
// Helper function to parse command parameters (string version - base function)
// Returns vector of parsed string parameters
// Example: parseCommandParamsStr("config set brightness 80", {"default", "0"})
//   -> returns {"brightness", "80"}
// Example: parseCommandParamsStr("config set brightness", {"default", "0"})
//   -> returns {"brightness", "0"} (uses default for missing 2nd param)
inline std::vector<std::string> parseCommandParamsStr(const std::string &cmd,
                                                      const std::vector<std::string> &defaults) {
  std::vector<std::string> result;

  // Find first space (after command name)
  size_t firstSpace = cmd.find(' ');
  if (firstSpace == std::string::npos) {
    return defaults; // No parameters, return all defaults
  }

  // Extract parameter string
  std::string params = cmd.substr(firstSpace + 1);

  // Parse parameters separated by spaces
  size_t pos = 0;
  size_t paramIndex = 0;

  while (pos < params.length() && paramIndex < defaults.size()) {
    // Skip leading spaces
    while (pos < params.length() && params[pos] == ' ') {
      pos++;
    }

    if (pos >= params.length())
      break;

    // Find end of current parameter (next space or end of string)
    size_t endPos = params.find(' ', pos);
    if (endPos == std::string::npos) {
      endPos = params.length();
    }

    // Extract parameter
    std::string paramStr = params.substr(pos, endPos - pos);
    result.push_back(paramStr);

    pos = endPos;
    paramIndex++;
  }

  // Fill remaining parameters with defaults
  for (size_t i = result.size(); i < defaults.size(); i++) {
    result.push_back(defaults[i]);
  }

  return result;
}

// Helper function to parse command parameters as floats (built on string version)
// Returns vector of parsed float values
// Example: parseCommandParams("range 1.5 3.0", {0.2f, 5.0f})
//   -> returns {1.5, 3.0} (uses provided values)
// Example: parseCommandParams("range 1.5 3.0", {0.2f, 5.0f, 0.1f})
//   -> returns {1.5, 3.0, 0.1f} (uses default for 3rd param)
inline std::vector<float> parseCommandParams(const std::string &cmd,
                                             const std::vector<float> &defaults) {
  // Convert float defaults to string defaults
  std::vector<std::string> strDefaults;
  for (float def : defaults) {
    strDefaults.push_back(std::to_string(def));
  }

  // Parse as strings first
  std::vector<std::string> strParams = parseCommandParamsStr(cmd, strDefaults);

  // Convert strings to floats
  std::vector<float> result;
  for (const std::string &str : strParams) {
    result.push_back(atof(str.c_str()));
  }

  return result;
}

//--SERIAL PRINTS-----------------------------------------------------
bool SerialTakeMutex(TickType_t blockTime = portMAX_DELAY);

inline void SerialGiveMutex() {
  xSemaphoreGive(serialMutex);
}

void SerialPrintSafe(const char *format, ...);
void SerialPrintlnSafe(const char *format, ...);
void SerialPrintHr(int rows = 1, int cols = 100);
void SerialPrintHrSafe(int rows = 1, int cols = 100);

//--TIME---------------------------------------------------------------
extern volatile uint64_t last_epoch_ms;
extern volatile uint32_t last_millis;

void syncTime();

inline uint64_t fastMillisSinceEpoch() {
  return last_epoch_ms + (millis() - last_millis);
}

//--MATH---------------------------------------------------------------
inline float mapFloat(float ip, float ipmin, float ipmax, float tomin, float tomax) {
  return tomin + (((tomax - tomin) * (ip - ipmin)) / (ipmax - ipmin));
}

//--COLORS-------------------------------------------------------------
/**
 * Blends two RGB565 colors with given proportion
 * @param color1 First color (RGB565 format)
 * @param color2 Second color (RGB565 format)
 * @param blend Blend ratio: 0-255, where 0=color2 only, 255=color1 only, 128=50/50 mix
 * @return Blended color in RGB565 format
 */
uint16_t colorsBlend(uint16_t color1, uint16_t color2, uint8_t blend);
uint16_t colorHsvToRgb565Gamma(uint8_t h, uint8_t s, uint8_t v);

//--MEMORY-------------------------------------------------------------
void printMemoryStatsSafe();
void printMemoryStatsCompact();
void nvs_dump();
void nvs_stats();
void nvs_clear_ns(const char *namespaceName);

//--HARDWARE-----------------------------------------------------------
bool findWireDevices();
const char *get_reset_reason_string(esp_reset_reason_t reason);
//--SERIAL INPUT-------------------------------------------------------
void SerialWaitForInput(bool printMessage = true);

inline void SerialWaitUntilInputWaitEnds() {
  while (waitingForInput) {
  };
}

inline float ReadAdc_SS_Outliers2(byte pin, int samples = 20) {
  float resultSum = 0.f;
  float sampleMin = 9999.f;
  float sampleMax = -9999.f;

  for (int i = 0; i < samples; i++) {
    float v = analogReadMilliVolts(pin);
    if (v < sampleMin)
      sampleMin = v;
    if (v > sampleMax)
      sampleMax = v;
    resultSum += v;
  }

  resultSum -= (sampleMin + sampleMax);
  return resultSum / (samples - 2) / 1000.f;
}

inline float ReadAdc_SS_Outliers(byte pin, int samples = 20, int outliers = 2) {
  constexpr int READADC_SAMPLES_MAX = 128;
  static float adc_samples[READADC_SAMPLES_MAX];
  float adc_sample_min;
  float adc_sample_max;
  int adc_sample_min_index;
  int adc_sample_max_index;

  if (samples > READADC_SAMPLES_MAX) {
    log_e(" too many samples (increase READADC_SAMPLES_MAX)");
    return -1.f;
  }
  int c = 0;
  float volts = 0;

  for (int i = 0; i < samples; i++) {
    float v = analogReadMilliVolts(pin);
    adc_samples[i] = v;
  }

  // TODO: optimize
  // Alternative 1: swap with last valid sample
  // adc_samples[adc_sample_min_index] = adc_samples[samples-1];
  // adc_samples[adc_sample_max_index] = adc_samples[samples-1];
  // adc_samples[samples-1] = -1.f;
  // Alternative 2: Calculate sum (for averaging anyway) and minus them &
  // samplesCount--
  while (outliers--) {
    // Find min&max
    adc_sample_min = 999999.f;
    adc_sample_max = -999999.f;
    for (int i = 0; i < samples; i++) {
      float v = adc_samples[i];
      if (v == -1.f)
        continue;

      if (v <= adc_sample_min) {
        adc_sample_min = v;
        adc_sample_min_index = i;
      }
      if (v >= adc_sample_max) {
        adc_sample_max = v;
        adc_sample_max_index = i;
      }
    }

    // Zero them
    adc_samples[adc_sample_min_index] = -1.f;
    adc_samples[adc_sample_max_index] = -1.f;
  }

  // Sum buffer one last time
  volts = 0.f;
  int count = 0;
  for (int i = 0; i < samples; i++) {
    if (adc_samples[i] != -1.f) {
      volts += adc_samples[i];
      count++;
    }
  }
  // Calculate average of non-outliers
  return volts / (count * 1000.f);
}
