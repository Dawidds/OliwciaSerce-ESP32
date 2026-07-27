#pragma once
#include <Arduino.h>
#include <Config_App.h>
#include <esp_heap_caps.h>

#include <Timers.hpp>

#ifndef CFG_TSKMGR_TASKS_MAX
#warning "CFG_TSKMGR_TASKS_MAX not defined! Please define it in Config_App.h Assuming default value of 8."
#define CFG_TSKMGR_TASKS_MAX 12
#endif

#ifndef CFG_TSKMGR_DELAY_FUNCTION
#define CFG_TSKMGR_DELAY_FUNCTION(ms) delay(ms)
#endif

typedef uint8_t TaskID;
#define TASK_ID_EMPTY 255

// Forward declaration
extern "C" void vApplicationStackOverflowHook(TaskHandle_t xTask, char* pcTaskName);

// Timer callback for task notification
void IRAM_ATTR timer_callback(void* arg);

// TODO: ADD CUSTOM DELAY() which before and after adjusts the timers

//--TASK STRUCT---------------------------------------------------------------
class Task {
  friend class TaskManager;

public:
  TaskHandle_t       handle            = nullptr;
  void*              param             = nullptr;
  TaskID             id                = TASK_ID_EMPTY;
  uint8_t            tCore             = 0;
  uint8_t            tPriority         = 0;
  uint16_t           stackSize         = 0; // Stack size in bytes (words*4)
  uint32_t           targetFrequency   = 0;
  uint32_t           targetLoopTimeUs  = 0; // 1000000 / targetFrequency
  bool               controlledByTimer = false;
  bool               managedBySystem   = false; // True if task is managed by FreeRTOS/system, not by TaskManager
  esp_timer_handle_t timerHandle       = nullptr;

  // Stats updated every one second - to be read
  float    totalSecondTimeMs         = 0; // (this/1000)*100 = %cpu time this second
  uint32_t totalSecondLoopsStarted   = 0; // "fps"
  float    totalSecondLoopsOvertimed = 0; // [% all loops] execution took longer than expected loop time

  // Current: not to be read, every second copied to totalSecond*
  SimpleTimer curSecondTimer; // time task was running (this second)
  float       curSecondTimeMs         = 0;
  uint32_t    curSecondLoopsStarted   = 0;
  uint32_t    curSecondLoopsOvertimed = 0;

  uint32_t curLoopSleepDebtUs = 0; // microseconds debt to add to next sleep (since sleep accepts ms only)
  uint32_t timeLastLoopStart  = 0;

  bool        isCreated() const;
  const char* getName() const;
  bool        getRunning() const;
  bool        setRunning(bool running = true); // suspend / resume task
  uint32_t    getFrequency() const;
  bool        isTimerControlled() const;
  bool        setFrequency(uint32_t frequency, bool controlledByTimer = false);
  bool        setPriority(UBaseType_t priority);

  // To be run at the beginning of the task function
  void TASK_FuncStart();

  // Main loop start method
  void TASK_LoopStart();

  // LoopStart version of execution controlled by timer via task notification
  inline void TASK_LoopStart_Timer() {
    curSecondTimer.stop();
    if (micros() - timeLastLoopStart > targetLoopTimeUs) { // overtime event
      curSecondLoopsOvertimed++;
    }

    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    curSecondLoopsStarted++;
    curSecondTimer.start();
    timeLastLoopStart = micros();
  }

  // LoopStart version with custom loop run condition
  inline void TASK_LoopStart_BeforeCondition() {
    curSecondTimer.stop();
  }

  inline void TASK_LoopStart_AfterCondition() {
    curSecondLoopsStarted++;
    curSecondTimer.start();
  }

  inline void TASK_ProfilerStop() {
    curSecondTimer.stop();
  }

  inline void TASK_ProfilerStart() {
    curSecondTimer.start();
  }

  // To be run in the middle of long running task functions which could be preempted
  // Helps calculating more accurate timing - when this is called by a task, system checks
  //   if its saved "what he thinks is current task" is correct. If not it means preemption so
  //   that we can stop counting time of that preempted task.
  // Function is practically free computationally so can be freely run like every loop iteration.
  // Running it 1000 times a second guarantees accurate timing (preemption happens not more often than that).
  void TASK_LoopInside();
};

//--TASK MANAGER---------------------------------------------------------------
extern Task tasks[CFG_TSKMGR_TASKS_MAX];

class TaskManager {
public:
  TaskManager();
  ~TaskManager() = default;

  Task* createTask(const char* name, BaseType_t coreID, UBaseType_t priority, TaskFunction_t function,
                   uint32_t targetFrequency = 0, uint16_t stackSize = 4096, bool controlledByTimer = false);

  // Used to bind existing (FreeRTOS-handled, mainly ArduinoLoop) task to TaskManager.
  // if no handle given will bind to currently running (like ArduinoLoop in setup()) task
  Task* createTaskManagedBySystem(const char* name, TaskHandle_t handle = nullptr);

  Task*         getTask(TaskID id);
  Task*         getCurrentTask();
  Task*         getTaskByTaskHandle(TaskHandle_t handle);
  size_t        getTaskCount();
  inline size_t getMaxTaskCount() {
    return CFG_TSKMGR_TASKS_MAX;
  }
  TaskID FindFreeTaskID();

  void PrintStats();
  void PrintStatsNew(); // New version using TableHelper
  void onUpdateStatsEverySecond(bool printStats = false);

private:
};

// Global instance declaration
extern TaskManager taskMgr;
