#pragma once
#include <AppDependencies.h>

#include "../AppOliwka.h"


void taskFuncMicHandler(void* param) {
  Task* task = (Task*)param;
  task->TASK_FuncStart();

  int32_t samples[SAMPLE_BLOCK_SIZE];
  size_t  bytes_read = 0;

  while (1) {
    task->TASK_LoopStart();

    i2s_channel_read(mic_i2s_handle, &samples, sizeof(samples), &bytes_read, portMAX_DELAY);

    if (bytes_read > 0) {
      int32_t max_val = 0;

      // Find the peak in this buffer
      for (int i = 0; i < (bytes_read / 4); i++) {
        int32_t val = abs(samples[i]);
        if (val > max_val)
          max_val = val;
      }

      // Check if peak exceeds threshold and debounce
      if (max_val > CLAP_THRESHOLD) {
        uint32_t now = millis();
        if (now - last_clap_time > DEBOUNCE_MS) {
          Serial.printf("CLAP DETECTED! Amplitude: %d\n", max_val);

          // --- TRIGGER YOUR LED TOGGLE LOGIC HERE ---

          last_clap_time = now;
        }
      }
    }
  }
}
