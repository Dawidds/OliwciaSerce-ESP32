#pragma once
#include <AppDependencies.h>


void taskFuncConsole(void* param) {
  Task* task = (Task*)param;
  task->TASK_FuncStart();
  while (1) {
    task->TASK_LoopStart();

    console.handleInput();
  }
}