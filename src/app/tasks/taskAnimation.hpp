#pragma once
#include <AppDependencies.h>

#include "../2dmapping.hpp"
#include "../AppOliwka.h"

// This task runs at 100Hz and calculates the animation frame
void taskFuncAnimation(void* param) {
  Task* task = (Task*)param;
  // AppOliwka* app = (AppOliwka*)Application; // Assuming global Application pointer or similar
  // mechanism, but here we might need to pass app instance Actually, we can access the global 'app'
  // instance if it's declared in main.cpp or similar. For now, let's assume 'app' is available
  // globally as 'extern AppOliwka app;'

  task->TASK_FuncStart();

  // Animation state
  uint8_t hue = 0;

  while (1) {
    task->TASK_LoopStart();

    if (app.currentEffect) {
      app.currentEffect->update(app.renderer.getLayer());
    }

    // Handle mirror / flip
    if (app.MIRRORED) {
      // app.renderer.getLayer().downsample(2);
      // app.renderer.getLayer().mirror(app.FLIPPED);
    }

    // 3. Process (Downsample + Gamma)
    app.renderer.processFrame(app.MIRRORED, app.FLIPPED);
    app.setBrightnessClamped(app.renderer.brightnessClamped);
  }
}
