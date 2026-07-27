#pragma once
// This file have config options for building SwatApp (App class).

#define CFG_APP_SERIAL_BAUDRATE 921600

#define CFG_APP_SETUP_DELAY_BEFORE_MS 1000

#define CFG_APP_ENABLE_CONSOLE
#define CFG_APP_CONSOLE_RUN_IN_ARDUINOLOOP 0
#define CFG_APP_CONSOLE_ENABLE_BINDINGS 1 // bind/unbind
#define CFG_APP_CONSOLE_BINDINGS_NS "app_console"
#define CFG_APP_CONSOLE_ADDCOMMANDS_PROFILES 1 // app.cfg.*
#define CFG_APP_CONSOLE_ADDCOMMANDS_TASKMGR 0  // tasks (0 - i provide own implementation)
#define CFG_APP_CONSOLE_ADDCOMMANDS_BASIC 1    // restart, delay, nvs.dump, bind/unbind
// #define CFG_APP_CONSOLE_COMMANDS_KEEP_SORTED 0 // keep commands always sorted

#define CFG_APP_ENABLE_TASKMANAGER
#define CFG_TSKMGR_TASKS_MAX 8
#define CFG_TSKMGR_DELAY_FUNCTION(ms) delay(ms)

#define CFG_APP_ENABLE_CONFIG_STORAGE
#define CFG_APP_CONFIG_NS "app_global"
#define CFG_APP_CONFIG_PROFILE_PREFIX "CFG"
#define CFG_APP_CONFIG_PROFILE_DEFAULT "default"

#define CFG_APP_ENABLE_UI
#define CFG_UI_CHANNEL_LABEL_NAME_LENGTH 16
#define CFG_UI_CHANNEL_LABEL_VALUE_MAX_LENGTH 16
#define CFG_UI_CHANNELS_USE_RAINBOW_COLORS 1