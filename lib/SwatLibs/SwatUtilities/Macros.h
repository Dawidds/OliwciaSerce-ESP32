#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define TFT_GRAY_00 0x0000 // 0,0,0     - Black
#define TFT_GRAY_01 0x0841 // 1,2,1
#define TFT_GRAY_02 0x1082 // 2,4,2
#define TFT_GRAY_03 0x18C3 // 3,6,3
#define TFT_GRAY_04 0x2104 // 4,8,4
#define TFT_GRAY_05 0x2945 // 5,10,5
#define TFT_GRAY_06 0x3186 // 6,12,6
#define TFT_GRAY_07 0x39C7 // 7,14,7
#define TFT_GRAY_08 0x4208 // 8,16,8
#define TFT_GRAY_09 0x4A49 // 9,18,9
#define TFT_GRAY_10 0x528A // 10,20,10
#define TFT_GRAY_11 0x5ACB // 11,22,11
#define TFT_GRAY_12 0x630C // 12,24,12
#define TFT_GRAY_13 0x6B4D // 13,26,13
#define TFT_GRAY_14 0x738E // 14,28,14
#define TFT_GRAY_15 0x7BCF // 15,30,15
#define TFT_GRAY_16 0x8410 // 16,32,16
#define TFT_GRAY_17 0x8C51 // 17,34,17
#define TFT_GRAY_18 0x9492 // 18,36,18
#define TFT_GRAY_19 0x9CD3 // 19,38,19
#define TFT_GRAY_20 0xA514 // 20,40,20
#define TFT_GRAY_21 0xAD55 // 21,42,21
#define TFT_GRAY_22 0xB596 // 22,44,22
#define TFT_GRAY_23 0xBDD7 // 23,46,23
#define TFT_GRAY_24 0xC618 // 24,48,24
#define TFT_GRAY_25 0xCE59 // 25,50,25
#define TFT_GRAY_26 0xD69A // 26,52,26
#define TFT_GRAY_27 0xDEDB // 27,54,27
#define TFT_GRAY_28 0xE71C // 28,56,28
#define TFT_GRAY_29 0xEF5D // 29,58,29
#define TFT_GRAY_30 0xF79E // 30,60,30
#define TFT_GRAY_31 0xFFFF // 31,63,31  - White
#define TFT_GRAY(level) (((level) << 11) | (((level) << 1) << 5) | (level))

#define FLAG_TO_STRING(flags, flag) ((flags & flag) ? #flag " " : "")
// Usage:
// uint8_t myFlags = OUTPUT_TELEPLOT | OUTPUT_CONSOLE;
// Serial.printf("Flags: %s%s%s\n",
//     FLAG_TO_STRING(myFlags, OUTPUT_TELEPLOT),
//     FLAG_TO_STRING(myFlags, OUTPUT_SWATPLOT),
//     FLAG_TO_STRING(myFlags, OUTPUT_CONSOLE)
// );

// TFT MUTEX
#define TFT_MUTEX_TAKE()                                                                                               \
  do {                                                                                                                 \
    if (!xSemaphoreTake((tftMutex), portMAX_DELAY)) {                                                                  \
      log_w("Unable to take TFT mutex");                                                                               \
    }                                                                                                                  \
  } while (0)

#define TFT_MUTEX_TAKE_TIME(time)                                                                                      \
  do {                                                                                                                 \
    if (!xSemaphoreTake((tftMutex), (time))) {                                                                         \
      log_w("Unable to take TFT mutex");                                                                               \
    }                                                                                                                  \
  } while (0)

#define TFT_MUTEX_GIVE()                                                                                               \
  do {                                                                                                                 \
    if (!xSemaphoreGive((tftMutex))) {                                                                                 \
      log_w("Unable to give TFT mutex");                                                                               \
    }                                                                                                                  \
  } while (0)


// SERIAL MUTEX

#define SERIAL_MUTEX_TAKE()                                                                                            \
  do {                                                                                                                 \
    if (!xSemaphoreTake((serialMutex), portMAX_DELAY)) {                                                               \
      log_w("Unable to take SERIAL mutex");                                                                            \
    }                                                                                                                  \
  } while (0)

#define SERIAL_MUTEX_TAKE_TIME(time)                                                                                   \
  do {                                                                                                                 \
    if (!xSemaphoreTake((serialMutex), (time))) {                                                                      \
      log_w("Unable to take SERIAL mutex");                                                                            \
    }                                                                                                                  \
  } while (0)

#define SERIAL_MUTEX_GIVE()                                                                                            \
  do {                                                                                                                 \
    if (!xSemaphoreGive((serialMutex))) {                                                                              \
      log_w("Unable to give SERIAL mutex");                                                                            \
    }                                                                                                                  \
  } while (0)


// BITWISE FLAG CHECK MACRO
// Returns true if all bits in 'flags' are set in 'var'
#define BITFLAG_CHECK_MULTIPLE(var, flags) (((var) & (flags)) == (flags))
