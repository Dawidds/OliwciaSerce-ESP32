#pragma once
#include <AppDependencies.h>

#include "../AppOliwka.h"

// This task runs at 400Hz+ and handles dithering + hardware output
void taskFuncLeds(void* param) {
  Task* task = (Task*)param;
  task->TASK_FuncStart();


  while (1) {
    task->TASK_LoopStart();

    // Render and Show
    app.renderer.show(app.leds, app.BRIGHTNESS);
  }
}
