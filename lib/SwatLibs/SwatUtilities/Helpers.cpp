#include "Helpers.h"

#include <nvs.h>
#include <nvs_flash.h>

volatile uint8_t waitingForInput = 0;

//--TIME GLOBALS-------------------------------------------------------
volatile uint64_t last_epoch_ms = 0;
volatile uint32_t last_millis   = 0;

//--SERIAL PRINTS-----------------------------------------------------
bool SerialTakeMutex(TickType_t blockTime) {
  if (xSemaphoreTake(serialMutex, blockTime)) {
    return true;
  }
  log_w("Unable to take SERIAL mutex");
  return false;
}

void SerialPrintSafe(const char* format, ...) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    Serial.flush();          // Wait for any previous transmission to complete
    static char buffer[256]; // Static = allocated once in .bss, not on stack
    va_list     args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    Serial.print(buffer);
    va_end(args);
    xSemaphoreGive(serialMutex);
  }
}

void SerialPrintlnSafe(const char* format, ...) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    static char buffer[256]; // Static = allocated once in .bss, not on stack
    Serial.flush();          // Wait for any previous transmission to complete
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    Serial.println(buffer);
    xSemaphoreGive(serialMutex);
  }
}

void SerialPrintHr(int rows, int cols) {
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      Serial.print("-");
    }
    Serial.println();
  }
}

void SerialPrintHrSafe(int rows, int cols) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    SerialPrintHr(rows, cols);
    xSemaphoreGive(serialMutex);
  }
}

//--TIME---------------------------------------------------------------
void syncTime() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  last_epoch_ms = (uint64_t)tv.tv_sec * 1000 + (tv.tv_usec / 1000);
  last_millis   = millis();
  log_d("System time synced to epoch ms: %lu", last_epoch_ms);
}

//--MEMORY-------------------------------------------------------------
void printMemoryStatsSafe() {
  if (!SerialTakeMutex()) return;
  Serial.println("========================================");
  Serial.println("       MEMORY STATISTICS");
  Serial.println("========================================");

  // ===== INTERNAL RAM (HEAP) =====
  uint32_t heapTotal    = ESP.getHeapSize();
  uint32_t heapFree     = ESP.getFreeHeap();
  uint32_t heapUsed     = heapTotal - heapFree;
  uint32_t heapMinFree  = ESP.getMinFreeHeap();  // Lowest point ever reached
  uint32_t heapMaxAlloc = ESP.getMaxAllocHeap(); // Largest block that can be allocated

  Serial.println("\n--- Internal RAM (Heap) ---");
  Serial.printf("  Used:      %6u kB / %6u kB  (%3u%%)\n", heapUsed / 1024, heapTotal / 1024,
                (heapUsed * 100) / heapTotal);
  Serial.printf("  Free:      %6u kB\n", heapFree / 1024);
  Serial.printf("  Min Free:  %6u kB  (lowest point since boot)\n", heapMinFree / 1024);
  Serial.printf("  Max Alloc: %6u kB  (largest contiguous block)\n", heapMaxAlloc / 1024);

  // ===== PSRAM (if available) =====
  uint32_t psramTotal = ESP.getPsramSize();
  if (psramTotal > 0) {
    uint32_t psramFree     = ESP.getFreePsram();
    uint32_t psramUsed     = psramTotal - psramFree;
    uint32_t psramMinFree  = ESP.getMinFreePsram();
    uint32_t psramMaxAlloc = ESP.getMaxAllocPsram();

    Serial.println("\n--- PSRAM (External RAM) ---");
    Serial.printf("  Used:      %6u kB / %6u kB  (%3u%%)\n", psramUsed / 1024, psramTotal / 1024,
                  (psramUsed * 100) / psramTotal);
    Serial.printf("  Free:      %6u kB\n", psramFree / 1024);
    Serial.printf("  Min Free:  %6u kB  (lowest point since boot)\n", psramMinFree / 1024);
    Serial.printf("  Max Alloc: %6u kB  (largest contiguous block)\n", psramMaxAlloc / 1024);
  }
  else {
    Serial.println("\n--- PSRAM ---");
    Serial.println("  Not available");
  }

  // ===== STATIC MEMORY (Approximation) =====
  extern uint8_t _bss_start;  // Start of BSS (uninitialized static)
  extern uint8_t _bss_end;    // End of BSS
  extern uint8_t _data_start; // Start of initialized data
  extern uint8_t _data_end;   // End of initialized data

  uint32_t bssSize    = &_bss_end - &_bss_start;
  uint32_t dataSize   = &_data_end - &_data_start;
  uint32_t staticUsed = bssSize + dataSize;

  Serial.println("\n--- Static Memory (Global/Static Variables) ---");
  Serial.printf("  .data:     %6u kB  (initialized globals)\n", dataSize / 1024);
  Serial.printf("  .bss:      %6u kB  (uninitialized globals)\n", bssSize / 1024);
  Serial.printf("  Total:     %6u kB\n", staticUsed / 1024);

  // ===== CHIP INFO =====
  Serial.println("\n--- Chip Information ---");
  Serial.printf("  Chip Model:     %s\n", ESP.getChipModel());
  Serial.printf("  Chip Revision:  %d\n", ESP.getChipRevision());
  Serial.printf("  CPU Cores:      %d\n", ESP.getChipCores());
  Serial.printf("  CPU Frequency:  %d MHz\n", ESP.getCpuFreqMHz());
  Serial.printf("  Flash Size:     %u MB\n", ESP.getFlashChipSize() / (1024 * 1024));

  // ===== SKETCH SIZE (Program Memory / Flash) =====
  uint32_t sketchSize  = ESP.getSketchSize();
  uint32_t sketchFree  = ESP.getFreeSketchSpace();
  uint32_t sketchTotal = sketchSize + sketchFree;

  Serial.println("\n--- Program Storage (Flash) ---");
  Serial.printf("  Sketch Used:   %6u kB / %6u kB  (%3u%%)\n", sketchSize / 1024, sketchTotal / 1024,
                (sketchSize * 100) / sketchTotal);
  Serial.printf("  Sketch Free:   %6u kB  (available for OTA)\n", sketchFree / 1024);

  Serial.println("========================================\n");
  SerialGiveMutex();
}

void printMemoryStatsCompact() {
  uint32_t heapTotal = ESP.getHeapSize();
  uint32_t heapFree  = ESP.getFreeHeap();
  uint32_t heapUsed  = heapTotal - heapFree;

  uint32_t psramTotal = ESP.getPsramSize();
  uint32_t psramFree  = ESP.getFreePsram();
  uint32_t psramUsed  = psramTotal - psramFree;

  extern uint8_t _bss_start, _bss_end, _data_start, _data_end;
  uint32_t       staticUsed = (&_bss_end - &_bss_start) + (&_data_end - &_data_start);

  Serial.printf("RAM: %u/%u kB (%u%%) | PSRAM: %u/%u kB (%u%%) | Static: %u kB\n", heapUsed / 1024, heapTotal / 1024,
                (heapUsed * 100) / heapTotal, psramUsed / 1024, psramTotal / 1024,
                psramTotal > 0 ? (psramUsed * 100) / psramTotal : 0, staticUsed / 1024);
}

void nvs_dump() {
  nvs_iterator_t it  = NULL;
  esp_err_t      res = nvs_entry_find("nvs", NULL, NVS_TYPE_ANY, &it);
  if (res != ESP_OK || it == NULL) {
    Serial.println("NVS is empty or error finding partition");
    return;
  }

  while (it != NULL) {
    nvs_entry_info_t info;
    nvs_entry_info(it, &info);

    // Skip internal namespaces
    if (strcmp(info.namespace_name, "nvs.net80211") == 0 || strcmp(info.namespace_name, "phy") == 0) {
      if (nvs_entry_next(&it) != ESP_OK) break;
      continue;
    }

    // Open the namespace to read the value
    nvs_handle_t handle;
    esp_err_t    err = nvs_open(info.namespace_name, NVS_READONLY, &handle);

    ::String valueStr = "<?>";

    if (err == ESP_OK) {
      // ... (rest of logic not shown here but loop continuation needs fix)
      nvs_close(handle);
    }

    // We can't iterate inside the IF easily without restructuring,
    // but the next tool call will handle the next() logic if I am careful with context.
    // Wait, let's just fix the loop structure in one go.


    if (err == ESP_OK) {
      switch (info.type) {
      case NVS_TYPE_U8: {
        uint8_t v;
        nvs_get_u8(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_I8: {
        int8_t v;
        nvs_get_i8(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_U16: {
        uint16_t v;
        nvs_get_u16(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_I16: {
        int16_t v;
        nvs_get_i16(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_U32: {
        uint32_t v;
        nvs_get_u32(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_I32: {
        int32_t v;
        nvs_get_i32(handle, info.key, &v);
        valueStr = ::String(v);
        break;
      }
      case NVS_TYPE_U64: {
        uint64_t v;
        nvs_get_u64(handle, info.key, &v);
        valueStr = "uint64";
        break;
      }
      case NVS_TYPE_I64: {
        int64_t v;
        nvs_get_i64(handle, info.key, &v);
        valueStr = "int64";
        break;
      }
      case NVS_TYPE_STR: {
        size_t len;
        if (nvs_get_str(handle, info.key, NULL, &len) == ESP_OK) {
          char* buf = new char[len];
          nvs_get_str(handle, info.key, buf, &len);
          valueStr = ::String(buf);
          delete[] buf;
        }
        break;
      }
      case NVS_TYPE_BLOB: {
        size_t len;
        nvs_get_blob(handle, info.key, NULL, &len);
        valueStr = "[BLOB: ";
        valueStr += len;
        valueStr += " bytes]";
        break;
      }
      }
      nvs_close(handle);
    }

    Serial.printf("[%s] %s (%d) = %s\n", info.namespace_name, info.key, info.type, valueStr.c_str());

    if (nvs_entry_next(&it) != ESP_OK) break;
  }
  if (it != NULL) nvs_release_iterator(it);
  Serial.println("----------------");
}

void nvs_stats() {
  nvs_stats_t nvs_stats;
  esp_err_t   err = nvs_get_stats(NULL, &nvs_stats);
  if (err == ESP_OK) {
    Serial.printf("NVS Stats:\n");
    Serial.printf("  Used entries:      %d\n", nvs_stats.used_entries);
    Serial.printf("  Free entries:      %d\n", nvs_stats.free_entries);
    Serial.printf("  Total entries:     %d\n", nvs_stats.total_entries);
    Serial.printf("  Namespace count:   %d\n", nvs_stats.namespace_count);
  }
  else {
    Serial.printf("Error getting NVS stats: %s\n", esp_err_to_name(err));
  }
}

void nvs_clear_ns(const char* namespaceName) {
  if (!namespaceName || strlen(namespaceName) == 0) {
    Serial.println("Error: Namespace name cannot be empty");
    return;
  }

  nvs_handle_t handle;
  esp_err_t    err = nvs_open(namespaceName, NVS_READWRITE, &handle);

  if (err != ESP_OK) {
    Serial.printf("Error: Failed to open namespace '%s': %s\n", namespaceName, esp_err_to_name(err));
    return;
  }

  err = nvs_erase_all(handle);
  if (err != ESP_OK) {
    Serial.printf("Error: Failed to clear namespace '%s': %s\n", namespaceName, esp_err_to_name(err));
    nvs_close(handle);
    return;
  }

  err = nvs_commit(handle);
  nvs_close(handle);

  if (err != ESP_OK) {
    Serial.printf("Error: Failed to commit changes to namespace '%s': %s\n", namespaceName, esp_err_to_name(err));
    return;
  }

  Serial.printf("Successfully cleared namespace '%s'\n", namespaceName);
}

//--HARDWARE-----------------------------------------------------------
bool findWireDevices() {
  byte error, address;
  int  nDevices = 0;

  Serial.println("Scanning for I2C devices ...");
  for (address = 0x01; address < 0x7f; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();
    if (error == 0) {
      Serial.printf("I2C device found at address 0x%02X\n", address);
      nDevices++;
    }
    else if (error != 2) {
      Serial.printf("Error %d at address 0x%02X\n", error, address);
    }
  }
  if (nDevices == 0) {
    Serial.println("No I2C devices found");
    return false;
  }

  return true;
}

const char* get_reset_reason_string(esp_reset_reason_t reason) {
  static const char* reset_reason_names[] = {
    "ESP_RST_UNKNOWN",    // Unknown reset
    "ESP_RST_POWERON",    // Power-on reset
    "ESP_RST_EXT",        // External pin reset
    "ESP_RST_SW",         // Software restart
    "ESP_RST_PANIC",      // Exception/panic reset
    "ESP_RST_INT_WDT",    // Interrupt watchdog reset
    "ESP_RST_TASK_WDT",   // Task watchdog reset
    "ESP_RST_WDT",        // Other watchdog reset
    "ESP_RST_DEEPSLEEP",  // Deep sleep wake reset
    "ESP_RST_BROWNOUT",   // Brownout reset
    "ESP_RST_SDIO",       // SDIO reset
    "ESP_RST_USB",        // USB peripheral reset
    "ESP_RST_JTAG",       // JTAG reset
    "ESP_RST_EFUSE",      // eFuse error reset
    "ESP_RST_PWR_GLITCH", // Power glitch reset
    "ESP_RST_CPU_LOCKUP"  // CPU lockup reset
  };

  constexpr size_t array_size = sizeof(reset_reason_names) / sizeof(reset_reason_names[0]);

  if ((int)reason < array_size) {
    return reset_reason_names[(int)reason];
  }
  else {
    return "Invalid reset reason";
  }
}

//--SERIAL INPUT-------------------------------------------------------
void SerialWaitForInput(bool printMessage) {
  waitingForInput = 1;
  if (printMessage) {
    Serial.printf("\nPress any key to continue...");
  }
  while (true) {
    if (Serial.available() > 0) {
      char c = Serial.read();
      if (c == '\n') {
        break;
      }
    }
    delay(1);
  }
  waitingForInput = 0;
}

//--COLORS-------------------------------------------------------------
/**
 * Blends two RGB565 colors with given proportion
 * @param color1 First color (RGB565 format)
 * @param color2 Second color (RGB565 format)
 * @param blend Blend ratio: 0-255, where 0=color2 only, 255=color1 only, 128=50/50 mix
 * @return Blended color in RGB565 format
 */
uint16_t colorsBlend(uint16_t color1, uint16_t color2, uint8_t blend) {
  // Extract RGB components from color1 (RGB565)
  uint8_t r1 = (color1 >> 11) & 0x1F; // 5 bits red
  uint8_t g1 = (color1 >> 5) & 0x3F;  // 6 bits green
  uint8_t b1 = color1 & 0x1F;         // 5 bits blue

  // Extract RGB components from color2 (RGB565)
  uint8_t r2 = (color2 >> 11) & 0x1F;
  uint8_t g2 = (color2 >> 5) & 0x3F;
  uint8_t b2 = color2 & 0x1F;

  // Blend each component
  uint8_t r = (r1 * blend + r2 * (255 - blend)) / 255;
  uint8_t g = (g1 * blend + g2 * (255 - blend)) / 255;
  uint8_t b = (b1 * blend + b2 * (255 - blend)) / 255;

  // Combine back to RGB565
  return (r << 11) | (g << 5) | b;
}

// Gamma correction helper (gamma ≈ 2.2)
static uint8_t gammaCorrect(float value) {
  // Clamp to [0,1]
  if (value < 0.0f) value = 0.0f;
  if (value > 1.0f) value = 1.0f;
  // Apply gamma correction
  return (uint8_t)(powf(value, 1.0f / 3.5f) * 255.0f + 0.5f);
}

uint16_t colorHsvToRgb565Gamma(uint8_t h, uint8_t s, uint8_t v) {
  float hf = h / 255.0f * 360.0f;
  float sf = s / 255.0f;
  float vf = v / 255.0f;

  int   i = int(hf / 60.0f) % 6;
  float f = (hf / 60.0f) - i;
  float p = vf * (1.0f - sf);
  float q = vf * (1.0f - f * sf);
  float t = vf * (1.0f - (1.0f - f) * sf);

  float r, g, b;
  switch (i) {
  case 0:
    r = vf;
    g = t;
    b = p;
    break;
  case 1:
    r = q;
    g = vf;
    b = p;
    break;
  case 2:
    r = p;
    g = vf;
    b = t;
    break;
  case 3:
    r = p;
    g = q;
    b = vf;
    break;
  case 4:
    r = t;
    g = p;
    b = vf;
    break;
  default:
    r = vf;
    g = p;
    b = q;
    break;
  }

  // Gamma correction
  uint8_t R = gammaCorrect(r);
  uint8_t G = gammaCorrect(g);
  uint8_t B = gammaCorrect(b);

  // Convert to RGB565
  return ((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3);
}