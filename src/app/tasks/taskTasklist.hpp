#pragma once
#include <AppDependencies.h>


void taskFuncTasklist(void* param) {
  Task* task = (Task*)param;
  task->TASK_FuncStart();
  for (;;) {
    task->TASK_LoopStart();

    taskMgr.onUpdateStatsEverySecond();
  }
}