#pragma once
#include <Arduino.h>

#include <IFlaggable.h>
#include <cstdio>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

extern SemaphoreHandle_t serialMutex;

inline bool SerialMutexTake() {
  if (serialMutex) {
    return xSemaphoreTake(serialMutex, portMAX_DELAY) == pdTRUE;
  }
  return true;
}

inline void SerialMutexGive() {
  if (serialMutex) {
    xSemaphoreGive(serialMutex);
  }
}

// Enum for ANSI colors and styles
enum class ConsoleColor {
  // Standard foreground colors
  Default = 39,
  Black   = 30,
  Red     = 31,
  Green   = 32,
  Yellow  = 33,
  Blue    = 34,
  Magenta = 35,
  Cyan    = 36,
  White   = 37,

  // Bright foreground colors
  BrightBlack   = 90,
  BrightRed     = 91,
  BrightGreen   = 92,
  BrightYellow  = 93,
  BrightBlue    = 94,
  BrightMagenta = 95,
  BrightCyan    = 96,
  BrightWhite   = 97,

  // Background colors
  BgDefault = 49,
  BgBlack   = 40,
  BgRed     = 41,
  BgGreen   = 42,
  BgYellow  = 43,
  BgBlue    = 44,
  BgMagenta = 45,
  BgCyan    = 46,
  BgWhite   = 47,

  // Bright background colors
  BgBrightBlack   = 100,
  BgBrightRed     = 101,
  BgBrightGreen   = 102,
  BgBrightYellow  = 103,
  BgBrightBlue    = 104,
  BgBrightMagenta = 105,
  BgBrightCyan    = 106,
  BgBrightWhite   = 107,

  // Text styles
  Bold          = 1,
  Dim           = 2,
  Italic        = 3,
  Underline     = 4,
  Blink         = 5,
  Reverse       = 7,
  Hidden        = 8,
  Strikethrough = 9,

  // Reset
  Reset = 0
};

// Initialize serial
inline bool SerialInit(unsigned long baudRate = 115200) {
  Serial.begin(baudRate);
  serialMutex = xSemaphoreCreateMutex();
  return true;
}

// Helper to print with \r\n conversion (must be called inside mutex)
inline void _serialPrintInternal(const char* str) {
  const char* start = str;
  const char* p     = str;
  while (*p) {
    if (*p == '\n') {
      if (p > start) {
        Serial.write((const uint8_t*)start, p - start);
      }
      Serial.write('\r');
      start = p;
    }
    p++;
  }
  if (p > start) {
    Serial.write((const uint8_t*)start, p - start);
  }
}

// Thread-safe serial print (uses mutex)
inline void SerialPrint(const char* str) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    _serialPrintInternal(str);
    xSemaphoreGive(serialMutex);
  }
}

// Set single color/style
inline void SerialSetColor(ConsoleColor color) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    Serial.printf("\033[%dm", static_cast<int>(color));
    xSemaphoreGive(serialMutex);
  }
}

inline void SerialSetColorUnsafe(ConsoleColor color) {
  Serial.printf("\033[%dm", static_cast<int>(color));
}

// Set multiple colors/styles
inline void SerialSetColor(std::initializer_list<ConsoleColor> styles) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    Serial.print("\033[");
    bool first = true;
    for (auto style : styles) {
      if (!first) Serial.print(";");
      Serial.print(static_cast<int>(style));
      first = false;
    }
    Serial.print("m");
    xSemaphoreGive(serialMutex);
  }
}

inline void SerialSetColorUnsafe(std::initializer_list<ConsoleColor> styles) {
  Serial.print("\033[");
  bool first = true;
  for (auto style : styles) {
    if (!first) Serial.print(";");
    Serial.print(static_cast<int>(style));
    first = false;
  }
  Serial.print("m");
}

// Reset all colors/styles
inline void SerialResetColor() {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    Serial.print("\033[0m");
    xSemaphoreGive(serialMutex);
  }
}

inline void SerialResetColorUnsafe() {
  Serial.print("\033[0m");
}

// Thread-safe serial print with formatting
inline void SerialPrintf(const char* fmt, ...) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    static char buffer[256];
    va_list     args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    _serialPrintInternal(buffer);
    xSemaphoreGive(serialMutex);
  }
}

// Thread-safe colored print
inline void SerialPrintf(ConsoleColor color, const char* fmt, ...) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    static char buffer[256];

    // Set color
    Serial.printf("\033[%dm", static_cast<int>(color));

    // Print formatted text
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    _serialPrintInternal(buffer);

    // Reset color
    Serial.print("\033[0m");

    xSemaphoreGive(serialMutex);
  }
}

// Thread-safe multi-style print (e.g., Bold + Italic + Red)
inline void SerialPrintf(std::initializer_list<ConsoleColor> styles, const char* fmt, ...) {
  if (xSemaphoreTake(serialMutex, portMAX_DELAY)) {
    static char buffer[256];

    // Build combined style code: \033[1;3;31m
    Serial.print("\033[");
    bool first = true;
    for (auto style : styles) {
      if (!first) Serial.print(";");
      Serial.print(static_cast<int>(style));
      first = false;
    }
    Serial.print("m");

    // Print formatted text
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    _serialPrintInternal(buffer);

    // Reset all styles
    Serial.print("\033[0m");

    xSemaphoreGive(serialMutex);
  }
}

// -- CURSOR MOVEMENT -----------------------------------------------------------------------

// Unsafe cursor movement (must be called inside mutex)
inline void SerialCursorUpUnsafe(int n) {
  if (n > 0) Serial.printf("\033[%dA", n);
}

inline void SerialCursorDownUnsafe(int n) {
  if (n > 0) Serial.printf("\033[%dB", n);
}

inline void SerialCursorRightUnsafe(int n) {
  if (n > 0) Serial.printf("\033[%dC", n);
}

inline void SerialCursorLeftUnsafe(int n) {
  if (n > 0) Serial.printf("\033[%dD", n);
}

// Absolute positioning (1-based)
inline void SerialCursorMoveToUnsafe(int row, int col) {
  Serial.printf("\033[%d;%dH", row, col);
}

inline void SerialCursorMoveToColUnsafe(int col) {
  Serial.printf("\033[%dG", col);
}

inline void SerialCursorSavePositionUnsafe() {
  Serial.print("\0337"); // DEC save
}

inline void SerialCursorRestorePositionUnsafe() {
  Serial.print("\0338"); // DEC restore
}

// Safe cursor movement (acquires mutex)
inline void SerialCursorOffset(int rows, int cols) {
  if (SerialMutexTake()) {
    if (rows < 0)
      SerialCursorUpUnsafe(-rows);
    else if (rows > 0)
      SerialCursorDownUnsafe(rows);

    if (cols < 0)
      SerialCursorLeftUnsafe(-cols);
    else if (cols > 0)
      SerialCursorRightUnsafe(cols);

    SerialMutexGive();
  }
}

inline void SerialCursorMoveTo(int row, int col) {
  if (SerialMutexTake()) {
    SerialCursorMoveToUnsafe(row, col);
    SerialMutexGive();
  }
}

inline void SerialCursorMoveToCol(int col) {
  if (SerialMutexTake()) {
    SerialCursorMoveToColUnsafe(col);
    SerialMutexGive();
  }
}

inline void SerialCursorSavePosition() {
  if (SerialMutexTake()) {
    SerialCursorSavePositionUnsafe();
    SerialMutexGive();
  }
}

inline void SerialCursorRestorePosition() {
  if (SerialMutexTake()) {
    SerialCursorRestorePositionUnsafe();
    SerialMutexGive();
  }
}

inline void SerialCursorReserveEmptyLines(int rows) {
  if (rows <= 0) return;
  if (SerialMutexTake()) {
    // Print newlines to scroll buffer/create space
    for (int i = 0; i < rows; i++) {
      Serial.print("\n");
    }
    // Move cursor back up to original position
    SerialCursorUpUnsafe(rows);
    SerialMutexGive();
  }
}

// -- PRINT VARIABLES -----------------------------------------------------------------------
// 1. Base case for recursion (stops the loop)
inline void _printVarsRec() {
}

// 2. Recursive template: takes one name+value pair, prints it, then calls itself with the rest
template <typename T, typename... Args> inline void _printVarsRec(const char* name, T val, Args... args) {
  Serial.print(name);
  Serial.print(":");
  Serial.print(val);

  // If there are more arguments left, print a comma
  if (sizeof...(args) > 0) {
    Serial.print(", ");
  }

  _printVarsRec(args...);
}

// 3. Main wrapper function
// Usage: SerialPrintVars("var1", var1, "var2", var2, ...)
// Output: (var1:value1, var2:value2, ...)
// Or simpler usage with PV macro: SerialPrintVars(PV(var1), PV(var2), ...)
template <typename... Args> inline void SerialPrintVars(Args... args) {
  Serial.print("(");
  _printVarsRec(args...);
  Serial.println(")");
}

// 4. Helper Macro to automatically stringify variable names
#define PV(x) #x, x

// -- END PRINT VARIABLES -------------------------------------------------------------------

template <typename T> void SerialPrintFlags(const IFlaggable<T>& obj) {
  SerialMutexTake();

  auto flags = obj.getFlags();
  Serial.printf("Flags: 0x%032b\n", flags);

  for (int i = 0; i < obj.getPossibleFlagsCount(); i++) {
    auto& flagDesc = obj.getPossibleFlags()[i];
    if (flags & flagDesc.flag) {
      if (flagDesc.type == FLAG_WARNING) {
        SerialSetColorUnsafe({ConsoleColor::Bold, ConsoleColor::BgYellow});
      }
      else if (flagDesc.type == FLAG_ERROR) {
        SerialSetColorUnsafe({ConsoleColor::Bold, ConsoleColor::BgBrightRed});
      }
      else if (flagDesc.type == FLAG_SUCCESS) {
        SerialSetColorUnsafe({ConsoleColor::Bold, ConsoleColor::BgGreen});
      }
      else if (flagDesc.type == FLAG_FAILURE) {
        SerialSetColorUnsafe({ConsoleColor::Bold, ConsoleColor::BgBrightRed});
      }
      else {
        SerialSetColorUnsafe({ConsoleColor::BgBrightBlack});
      }
      Serial.printf(" %s ", flagDesc.name);
      SerialResetColorUnsafe();
      Serial.print(" ");
    }
  }

  SerialMutexGive();
}