#include "TaskManager.h"

#include "Helpers.h"
#include "TableHelper.h"

// Global tasks array definition
Task tasks[CFG_TSKMGR_TASKS_MAX];

// Global TaskManager instance definition
TaskManager taskMgr;

//--INTERRUPTS---------------------------------------------------------------
extern "C" void vApplicationStackOverflowHook(TaskHandle_t xTask, char* pcTaskName) {
  log_e("Stack overflow in task %s", pcTaskName);
  SerialPrintSafe("Stack overflow in task %s\n", pcTaskName);
  CFG_TSKMGR_DELAY_FUNCTION(3000);
  esp_restart();
}

void IRAM_ATTR timer_callback(void* arg) {
  BaseType_t xHigherPriorityTaskWoken = pdFALSE;
  vTaskNotifyGiveFromISR((TaskHandle_t)arg, &xHigherPriorityTaskWoken);

  if (xHigherPriorityTaskWoken) {
    portYIELD_FROM_ISR();
  }
}

//--TASK STRUCT IMPLEMENTATION---------------------------------------------------------------
bool Task::isCreated() const {
  return handle != nullptr;
}

const char* Task::getName() const {
  if (handle == nullptr) return "N/A";
  return pcTaskGetName(handle);
}

void Task::TASK_FuncStart() {
  CFG_TSKMGR_DELAY_FUNCTION(50);

  curSecondTimer.start();
  timeLastLoopStart = micros();
}

void Task::TASK_LoopStart() {
  // If timer is controlled by task notification - use that version
  if (controlledByTimer) {
    TASK_LoopStart_Timer();
    return;
  }

  // If targetFrequency disabled - just yield
  if (targetFrequency == 0) {
    curSecondTimer.stop();
    yield();
    curSecondLoopsStarted++;
    curSecondTimer.start();
    return;
  }

  // Regulated frequency - calculate delay needed
  uint32_t timeSinceLastLoopStartUs = micros() - timeLastLoopStart;
  int32_t  timeToSleepUs            = targetLoopTimeUs - timeSinceLastLoopStartUs + curLoopSleepDebtUs;

  if (timeToSleepUs > 0) { // we are early, can sleep
    uint32_t toSleepMs = timeToSleepUs / 1000;
    curLoopSleepDebtUs = timeToSleepUs % 1000;

    curSecondTimer.stop();
    CFG_TSKMGR_DELAY_FUNCTION(toSleepMs);
    curSecondTimer.start();
  }
  else {                       // we are late (overtimed), no sleep this time
    curSecondLoopsOvertimed++; // that should be only if >0 but since us ok.
    curSecondTimer.stop();
    yield(); // TODO why is that? (i guess bad way of handling watchdog or something?)
    curSecondTimer.start();
  }

  curSecondLoopsStarted++;
  timeLastLoopStart = micros();
}

void Task::TASK_LoopInside() {
}

bool Task::getRunning() const {
  if (handle == nullptr) return false;
  return eTaskGetState(handle) != eSuspended;
}

bool Task::setRunning(bool running) {
  if (handle == nullptr) return false;

  bool isCurrentlyRunning = getRunning();
  if (isCurrentlyRunning == running) return true; // No change needed

  if (running) {
    // Resume
    vTaskResume(handle);
    if (controlledByTimer && timerHandle != nullptr) {
      esp_timer_start_periodic(timerHandle, targetLoopTimeUs);
    }
  }
  else {
    // Suspend
    if (controlledByTimer && timerHandle != nullptr) {
      esp_timer_stop(timerHandle);
    }
    vTaskSuspend(handle);
  }
  return true;
}

uint32_t Task::getFrequency() const {
  return targetFrequency;
}

bool Task::isTimerControlled() const {
  return controlledByTimer;
}

bool Task::setFrequency(uint32_t frequency, bool useTimer) {
  if (handle == nullptr) return false;

  // Update config
  targetFrequency = frequency;
  if (targetFrequency > 0) {
    targetLoopTimeUs = 1000000 / targetFrequency;
  }
  else {
    targetLoopTimeUs = 0;
  }

  // Handle timer changes
  if (controlledByTimer) {
    // Was timer controlled
    if (useTimer) {
      // Still timer controlled - update timer
      if (timerHandle != nullptr) {
        esp_timer_stop(timerHandle);
        if (targetFrequency > 0) {
          esp_timer_start_periodic(timerHandle, targetLoopTimeUs);
        }
      }
    }
    else {
      // Switching to delay controlled
      if (timerHandle != nullptr) {
        esp_timer_stop(timerHandle);
        esp_timer_delete(timerHandle);
        timerHandle = nullptr;
      }
      controlledByTimer = false;
    }
  }
  else {
    // Was delay controlled
    if (useTimer) {
      // Switching to timer controlled
      controlledByTimer = true;

      // Create new timer
      char timerName[10] = {0};
      snprintf(timerName, sizeof(timerName), "tsk%d_tm", id);
      const esp_timer_create_args_t timer_args = {
        .callback = &timer_callback, .arg = handle, .name = timerName, .skip_unhandled_events = false};

      esp_err_t err = esp_timer_create(&timer_args, &timerHandle);
      if (err == ESP_OK && targetFrequency > 0) {
        esp_timer_start_periodic(timerHandle, targetLoopTimeUs);
      }
    }
    else {
      // Still delay controlled - nothing more to do (variables updated above)
    }
  }

  return true;
}
bool Task::setPriority(UBaseType_t priority) {
  if (handle == nullptr) return false;

  vTaskPrioritySet(handle, priority);
  tPriority = priority;
  return true;
}
//--TASK MANAGER IMPLEMENTATION---------------------------------------------------------------
TaskManager::TaskManager() {
  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    tasks[i].id = (TaskID)i;
  }
}

Task* TaskManager::createTask(const char* name, BaseType_t coreID, UBaseType_t priority, TaskFunction_t function,
                              uint32_t targetFrequency, uint16_t stackSize, bool controlledByTimer) {
  // Check parameters
  if (targetFrequency > 1000 && !controlledByTimer) {
    log_w("For very high frequency tasks (>1000Hz) it's recommended to use controlledByTimer=true");
  }
  if (0 && targetFrequency == 0 && controlledByTimer) {
    log_e("targetFrequency have to be set when controlledByTimer=true");
    return nullptr;
  }

  TaskID id = FindFreeTaskID();
  if (id == TASK_ID_EMPTY) {
    log_e("TaskManager::createTask() - no free task slots (increase CFG_TSKMGR_TASKS_MAX).");
    return nullptr;
  }

  Task* task = &tasks[id];
  if (task->handle != nullptr) {
    log_e("Given TaskID slot is not free. This should never happen.");
    return nullptr;
  }

  void*      parameters = (void*)task; // pass task pointer as parameter
  BaseType_t res = xTaskCreatePinnedToCore(function, name, stackSize, parameters, priority, &task->handle, coreID);
  if (res != pdPASS) {
    log_e("xTaskCreatePinnedToCore() failed.");
    task->handle = nullptr;
    return nullptr;
  }

  task->stackSize       = stackSize * sizeof(StackType_t); // Convert words to bytes
  task->targetFrequency = targetFrequency;
  if (targetFrequency > 0) task->targetLoopTimeUs = 1000000 / targetFrequency;
  task->tCore     = coreID;
  task->tPriority = priority;
  if (controlledByTimer) {
    task->controlledByTimer = true;

    // Create esp_timer for this task
    char timerName[10] = {0};
    snprintf(timerName, sizeof(timerName), "tsk%d_tm", id);
    const esp_timer_create_args_t timer_args = {
      .callback = &timer_callback, .arg = task->handle, .name = timerName, .skip_unhandled_events = false};
    esp_err_t err = esp_timer_create(&timer_args, &task->timerHandle);
    if (err != ESP_OK) { // handle errors
      log_e("esp_timer_create() failed for task \"%s\"(TaskID=%d).", name, id);
      vTaskDelete(task->handle);
      task->handle      = nullptr;
      task->timerHandle = nullptr;
      return nullptr;
    }
    err = esp_timer_start_periodic(task->timerHandle, task->targetLoopTimeUs);
    if (err != ESP_OK) { // handle errors
      log_e("esp_timer_start_periodic() failed for task \"%s\"(TaskID=%d).", name, id);
      vTaskDelete(task->handle);
      task->handle = nullptr;
      esp_timer_delete(task->timerHandle);
      task->timerHandle = nullptr;
      return nullptr;
    }
  }

  // Log task creation
  if (controlledByTimer) {
    // log_i("Created TIMER-CONTROLLED task \"%s\"(TaskID=%d) priority=%d targetFrequency=%dHz",
    // name,
    //       id, priority, targetFrequency);
  }
  else {
    // log_i("Created task \"%s\"(TaskID=%d) priority=%d targetFrequency=%dHz", name, id, priority,
    //       targetFrequency);
  }
  return task;
}

Task* TaskManager::createTaskManagedBySystem(const char* name, TaskHandle_t handle) {
  // If no handle provided, use the currently running task
  if (handle == nullptr) {
    handle = xTaskGetCurrentTaskHandle();
    if (handle == nullptr) {
      log_e("Failed to get current task handle");
      return nullptr;
    }
  }

  // Find a free slot
  TaskID id = FindFreeTaskID();
  if (id == TASK_ID_EMPTY) {
    log_e("TaskManager::createTaskManagedBySystem() - no free task slots (increase "
          "CFG_TSKMGR_TASKS_MAX).");
    return nullptr;
  }

  Task* task = &tasks[id];
  if (task->handle != nullptr) {
    log_e("Given TaskID slot is not free. This should never happen.");
    return nullptr;
  }

  // Bind to the existing task
  task->handle            = handle;
  task->managedBySystem   = true;
  task->controlledByTimer = false;
  task->timerHandle       = nullptr;
  task->targetFrequency   = 0;
  task->targetLoopTimeUs  = 0;

  // Get task info from FreeRTOS
  task->tPriority = uxTaskPriorityGet(handle);

// Get core affinity (ESP32 specific)
#if CONFIG_FREERTOS_UNICORE
  task->tCore = 0;
#else
  // Try to get core affinity - this is ESP32-specific
  task->tCore = xTaskGetAffinity(handle);
  if (task->tCore == tskNO_AFFINITY) {
    task->tCore = 255; // Indicate no affinity
  }
#endif

  // log_i("Bound system task \"%s\"(TaskID=%d) priority=%d core=%d", pcTaskGetName(handle), id,
  //       task->tPriority, task->tCore);

  return task;
}

Task* TaskManager::getTask(TaskID id) {
  if (id < 0 || id >= CFG_TSKMGR_TASKS_MAX) {
    log_e("Invalid TaskID: %d", id);
    return nullptr;
  }
  return &tasks[id];
}

Task* TaskManager::getCurrentTask() {
  TaskHandle_t handle = xTaskGetCurrentTaskHandle();
  if (handle == nullptr) {
    log_w("Failed to get current task handle");
    return nullptr;
  }

  return getTaskByTaskHandle(handle);
}

Task* TaskManager::getTaskByTaskHandle(TaskHandle_t handle) {
  if (handle == nullptr) {
    log_w("getTaskByTaskHandle() called with nullptr handle");
    return nullptr;
  }

  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    if (tasks[i].handle == handle) {
      return &tasks[i];
    }
  }

  log_w("No Task found matching given TaskHandle_t");
  return nullptr;
}

size_t TaskManager::getTaskCount() {
  size_t count = 0;
  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    if (tasks[i].handle != nullptr) {
      count++;
    }
  }
  return count;
}

TaskID TaskManager::FindFreeTaskID() {
  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    if (tasks[i].handle == nullptr) {
      return (TaskID)i;
    }
  }
  return TASK_ID_EMPTY;
}

void TaskManager::PrintStats() {
  SerialTakeMutex();
  Serial.printf("\n\n");
  printMemoryStatsCompact();
  Serial.printf("========================================================================================\n");
  Serial.printf(" ID | Name           #CORE | Pr |  Target ||    Freq |   CPU | Overt.| Memory max\n");
  Serial.printf("========================================================================================\n");
  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    Task* task = &tasks[i];
    if (task->handle == nullptr) continue;

    // Get stack usage info
    UBaseType_t highWaterMark = uxTaskGetStackHighWaterMark(task->handle);
    uint32_t    stackUsed     = 0;
    uint8_t     stackPercent  = 0;

    if (task->stackSize > 0) {
      // Calculate used stack: total - high water mark (in bytes)
      stackUsed    = task->stackSize - (highWaterMark * sizeof(StackType_t));
      stackPercent = (stackUsed * 100) / task->stackSize;
    }

    Serial.printf("%2d. |", task->id);
    Serial.printf(" %-18s#%d |", pcTaskGetName(task->handle), task->tCore);
    Serial.printf(" %2d |", task->tPriority);
    Serial.printf("%6dHz ||", task->targetFrequency);
    Serial.printf("%6dHz |", task->totalSecondLoopsStarted);
    Serial.printf("%5.1f%% |", task->totalSecondTimeMs / 10.f);
    if (task->totalSecondLoopsOvertimed > 0.f)
      Serial.printf("%5.1f%% |", task->totalSecondLoopsOvertimed);
    else
      Serial.printf("       |");
    // Display memory: percent/total bytes
    if (task->stackSize > 0)
      Serial.printf(" %2d%%/%5db\n", stackPercent, task->stackSize);
    else // system-managed tasks we dont know
      Serial.printf("            \n");
  }
  Serial.printf("========================================================================================\n");
  SerialGiveMutex();
}

void TaskManager::PrintStatsNew() {
  if (!SerialTakeMutex(100)) return;

  // Print memory stats header
  Serial.printf("\n");
  printMemoryStatsCompact();

  // Use a scoped block to ensure Table destructor runs before releasing mutex
  {
    using namespace TableHelper;
    // using enum Alignment;

    Table table;

    table.addColumn("ID", Alignment::RIGHT)
      .addColumn("Name", Alignment::LEFT)
      .addColumn("CORE", Alignment::CENTER)
      .addColumn("Pr", Alignment::RIGHT)
      .addColumn("Target", Alignment::RIGHT)
      .addColumn("Freq", Alignment::RIGHT)
      .addColumn("CPU", Alignment::RIGHT)
      .addColumn("Overt.", Alignment::CENTER)
      .addColumn("Memory max", Alignment::RIGHT);

    // Add rows for each task using fluent API
    for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
      Task* task = &tasks[i];
      if (task->handle == nullptr) continue;

      // Get stack usage info
      UBaseType_t highWaterMark = uxTaskGetStackHighWaterMark(task->handle);
      uint32_t    stackUsed     = 0;
      uint8_t     stackPercent  = 0;
      if (task->stackSize > 0) {
        stackUsed    = task->stackSize - (highWaterMark * sizeof(StackType_t));
        stackPercent = (stackUsed * 100) / task->stackSize;
      }
      bool isPaused = !task->getRunning();

      // CPU percentage for coloring
      float cpuPercent       = task->totalSecondTimeMs * 0.1f;
      float frequencyPercent = 999.f;
      if (task->targetFrequency > 0) frequencyPercent = task->totalSecondLoopsStarted / (float)task->targetFrequency;

      // Color - CPU
      ConsoleColor cpuColor = ConsoleColor::Default;
      if (cpuPercent > 60.0f)
        cpuColor = ConsoleColor::BrightRed;
      else if (cpuPercent > 30.0f)
        cpuColor = ConsoleColor::Yellow;
      else if (cpuPercent < 3.5f)
        cpuColor = ConsoleColor::BrightBlack;
      // Color - Target [frequency]
      ConsoleColor targetColor = ConsoleColor::Default;
      if (task->targetFrequency == 0) {
        targetColor = ConsoleColor::BrightBlack;
      }
      // Color - Frequency
      ConsoleColor freqColor = ConsoleColor::Default;
      if (frequencyPercent <= 0.7f)
        freqColor = ConsoleColor::BrightRed;
      else if (frequencyPercent <= 0.92f)
        freqColor = ConsoleColor::Yellow;
      else if (frequencyPercent >= 0.99f && frequencyPercent < 1.01f)
        freqColor = ConsoleColor::Default;
      else if (frequencyPercent > 1.01f)
        freqColor = ConsoleColor::Default;
      // Color - Overtime
      ConsoleColor overtimeColor = ConsoleColor::Default;
      if (task->totalSecondLoopsOvertimed >= 25.f)
        overtimeColor = ConsoleColor::BrightRed;
      else if (task->totalSecondLoopsOvertimed >= 5.f)
        overtimeColor = ConsoleColor::Yellow;
      // Color - Memory
      ConsoleColor memoryColor = ConsoleColor::Default;
      if (stackPercent >= 80)
        memoryColor = ConsoleColor::BrightRed;
      else if (stackPercent >= 65)
        memoryColor = ConsoleColor::Yellow;
      else if (stackPercent < 40)
        memoryColor = ConsoleColor::BrightBlack;

      // If paused, override all colors to gray
      if (isPaused) {
        cpuColor      = ConsoleColor::BrightBlack;
        freqColor     = ConsoleColor::BrightBlack;
        overtimeColor = ConsoleColor::BrightBlack;
        memoryColor   = ConsoleColor::BrightBlack;
      }

      // Build the row with conditional CPU coloring
      auto& rowBuilder = table.row();
      if (isPaused) {
        rowBuilder.withColor(ConsoleColor::BrightBlack);
      }

      rowBuilder.cellf("%d.", task->id)
        .cell(pcTaskGetName(task->handle))
        .cellf("#%d", task->tCore)
        .cellf("%d", task->tPriority)
        .cellfColored(targetColor, "%dHz", task->targetFrequency)
        .cellfColored(freqColor, "%dHz", task->totalSecondLoopsStarted)
        .cellfColored(cpuColor, "%.1f%%", cpuPercent)
        .cellColored(overtimeColor,
                     [&]() -> String {
                       if (task->totalSecondLoopsOvertimed > 0.f)
                         return String(task->totalSecondLoopsOvertimed, 1) + "%";
                       return String("");
                     })
        .cellColored(memoryColor, [&]() -> String {
          if (task->stackSize == 0) return String("");
          String result = String(stackPercent) + "%/ " + String(task->stackSize) + "b";
          return result;
        });
    }

    // Print the table
    table.print();

    // Table destructor runs here at end of scope, BEFORE releasing mutex
  }

  SerialGiveMutex();
}

void TaskManager::onUpdateStatsEverySecond(bool printStats) {
  for (int i = 0; i < CFG_TSKMGR_TASKS_MAX; i++) {
    Task* task = &tasks[i];
    if (task->handle == nullptr) continue;

    task->totalSecondTimeMs         = task->curSecondTimer.elapsed() / 1000.f;
    task->totalSecondLoopsStarted   = task->curSecondLoopsStarted;
    task->totalSecondLoopsOvertimed = task->curSecondLoopsOvertimed / (float)task->curSecondLoopsStarted * 100.f;

    task->curSecondTimer.reset();
    task->curSecondLoopsStarted   = 0;
    task->curSecondLoopsOvertimed = 0;
  }

  if (printStats) PrintStats();
}
