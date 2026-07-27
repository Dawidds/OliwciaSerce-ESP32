#pragma once
#include <AppDependencies.h>
#include <Preferences.h>
#include <functional>

class App {
  public:
  App() = default;
  virtual ~App() = default;

  virtual void setup();
  virtual void loop();

  void restart();

  void logError(const char *format, ...);
  void logWarning(const char *format, ...);
  void logInfo(const char *format, ...);
  void logDebug(const char *format, ...);
  void logSuccess(const char *format, ...);

  protected:
  // Runs given setup function and depending on result handles logging and stores status
  bool setupFeature(std::function<bool()> setupFunc, const char *featureName = nullptr,
                    bool *outResult = nullptr, bool continueOnFailure = true, bool silent = false);

#ifdef CFG_APP_ENABLE_CONSOLE
  bool consoleInitialized = false;
  virtual bool setupConsole();
#endif

#ifdef CFG_APP_ENABLE_TASKMANAGER
  bool taskMgrInitialized = false;
  void setupTaskManager();
#endif

#ifdef CFG_APP_ENABLE_CONFIG_STORAGE
  String configProfileName = CFG_APP_CONFIG_PROFILE_DEFAULT; // current profile name
  Preferences preferences;                                   // main app nvs storage

  bool configStorageLoaded = false;
  bool configProfileLoaded = false;
  bool setupLoadCurrentConfigProfile(); // reads variables of configProfileName profile

  bool configStorageLoad();
  bool configStorageSave();

  public:
  bool configProfileLoad(const char *profileName, bool setAsActive = true, bool silent = false);
  bool configProfileSaveAs(const char *profileName, bool setAsActive = true, bool silent = false);
  bool configProfileDelete(const char *profileName, bool silent = false);
  bool configProfileCreateEmpty(const char *profileName, bool silent = false);
  std::vector<String> configProfileGetList();
#endif
};