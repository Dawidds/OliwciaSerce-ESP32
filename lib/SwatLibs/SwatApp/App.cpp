#include "ConsoleCommands.h"
#include <App.h>
#include <Helpers.h>

bool App::setupFeature(std::function<bool()> setupFunc, const char *featureName, bool *outResult,
                       bool continueOnFailure, bool silent) {
  if (!silent && featureName)
    SerialPrintf({ConsoleColor::Italic}, "  -%s ", featureName);

  bool status = setupFunc();
  if (outResult) {
    *outResult = status;
  }

  if (status) {
    if (!silent)
      SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightGreen}, "OK\n");
  } else {
    if (!silent)
      SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "FAIL\n");

    if (!continueOnFailure) {
      if (!silent)
        logError("Setup failed. Aborting...");
      delay(5000);
      return false;
    }
  }
  return true;
}

//-- SETUP, LOOP ---------------------------------------------------------
void App::setup() {
  SerialInit(CFG_APP_SERIAL_BAUDRATE);
  if (CFG_APP_SETUP_DELAY_BEFORE_MS > 0) {
    SerialPrintf({ConsoleColor::BrightBlack}, "Waiting %dms before setup...\n",
                 CFG_APP_SETUP_DELAY_BEFORE_MS);
    delay(CFG_APP_SETUP_DELAY_BEFORE_MS);
  }

  logInfo("App setup started:");

#ifdef CFG_APP_ENABLE_CONSOLE
  APP_SETUP_FEATURE(setupConsole(), "Initializing Console...", &consoleInitialized);
#endif

#ifdef CFG_APP_ENABLE_CONFIG_STORAGE
  APP_SETUP_FEATURE(configStorageLoad(), "Loading NVS config...", &configStorageLoaded);
  APP_SETUP_FEATURE(setupLoadCurrentConfigProfile(), "Loading config profile...",
                    &configProfileLoaded);
#endif
}

void App::loop() {
#ifdef CFG_APP_ENABLE_CONSOLE
  if (CFG_APP_CONSOLE_RUN_IN_ARDUINOLOOP && consoleInitialized) {
    console.handleInput();
  }
#endif
}

//-- GENERAL DEFAULT FUNCTIONS ---------------------------------------------

void App::restart() {
  logInfo("Restarting ESP32...");
  delay(1000);
  ESP.restart();
}

//-- LOGGING FUNCTIONS ----------------------------------------------------

void App::logError(const char *format, ...) {
  static char buffer[512];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "%s\n", buffer);
}

void App::logWarning(const char *format, ...) {
  static char buffer[512];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightYellow}, "%s\n", buffer);
}

void App::logInfo(const char *format, ...) {
  static char buffer[512];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite}, "%s\n", buffer);
}

void App::logDebug(const char *format, ...) {
  static char buffer[512];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  SerialPrintf({ConsoleColor::Blue}, "%s\n", buffer);
}

void App::logSuccess(const char *format, ...) {
  static char buffer[512];
  va_list args;
  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightGreen}, "%s\n", buffer);
}

//-- CONDITIONAL: CONSOLE --------------------------------------------

#ifdef CFG_APP_ENABLE_CONSOLE
bool App::setupConsole() {
  console.begin();
  AppConsoleCommands::registerCommands(this, &console);
  console.setupCommandsSort();

  return true;
}
#endif

// CONDITIONAL: TASK MANAGER --------------------------------------------

#ifdef CFG_APP_ENABLE_TASKMANAGER
void App::setupTaskManager() {}
#endif

// CONDITIONAL: CONFIG STORAGE --------------------------------------------

#ifdef CFG_APP_ENABLE_CONFIG_STORAGE

bool App::setupLoadCurrentConfigProfile() {
  SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite},
               "(%s) ", configProfileName.c_str());

  bool success = console.configLoad(configProfileName, true, true);
  return success;
}

bool App::configStorageLoad() {
  // esp_err_t ret = nvs_flash_init();
  // if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
  //   nvs_flash_erase();
  //   ret = nvs_flash_init();
  // }
  // SerialPrintf({ConsoleColor::BrightGreen}, "NVS flash initialized with esp_err_t=%d\n", ret);

  // Load active profile
  if (!preferences.begin(CFG_APP_CONFIG_NS, false)) {
    logError("Failed to open NVS namespace '%s'", CFG_APP_CONFIG_NS);
    return false;
  }

  // Check if key exists to avoid error log on first run
  if (preferences.isKey("profile")) {
    configProfileName = preferences.getString("profile", CFG_APP_CONFIG_PROFILE_DEFAULT);
  } else {
    configProfileName = CFG_APP_CONFIG_PROFILE_DEFAULT;
  }

  preferences.end();

  return true;
}

bool App::configStorageSave() {
  preferences.begin(CFG_APP_CONFIG_NS, false);
  preferences.putString("profile", configProfileName);
  preferences.end();
  return true;
}

bool App::configProfileLoad(const char *profileName, bool setAsActive, bool silent) {
  bool success = console.configLoad(profileName, setAsActive, silent);
  if (success && setAsActive) {
    configProfileName = String(profileName);
    configStorageSave();
  }
  return success;
}

bool App::configProfileSaveAs(const char *profileName, bool setAsActive, bool silent) {
  // If profilename is empty string, use current profile name
  if (strlen(profileName) == 0) {
    profileName = configProfileName.c_str();
  }
  if (setAsActive) {
    configProfileName = String(profileName);
    configStorageSave();
  }

  return console.configSave(String(profileName), silent);
}

bool App::configProfileDelete(const char *profileName, bool silent) {
  return false;
}

bool App::configProfileCreateEmpty(const char *profileName, bool silent) {
  return false;
}

std::vector<String> App::configProfileGetList() {
  return std::vector<String>();
}

#endif