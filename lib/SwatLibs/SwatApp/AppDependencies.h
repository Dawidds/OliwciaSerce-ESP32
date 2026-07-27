#pragma once
// This file should be used by SApp to include necessary dependencies, based on Config_App.h
// settings

#include <Config_App.h>

// Macros for optional features
#define APP_OPTIONAL(feature, type, name) IF_##feature(type name;)

#define IF_CFG_APP_ENABLE_CONSOLE(...) __VA_ARGS__

// Macro to simplify setupFeature calls with member functions
#define APP_SETUP_FEATURE(funcCall, name, resultPtr, ...) \
  setupFeature([this]() { return funcCall; }, name, resultPtr, ##__VA_ARGS__)


// Include dependencies based on configuration
#ifdef CFG_APP_ENABLE_CONSOLE
#include <Console.h>
#endif

#ifdef CFG_APP_ENABLE_TASKMANAGER
#include <TaskManager.h>
#endif