#pragma once
#include <Arduino.h>
#include <Config_App.h>
#include <Helpers.h>
#include <Preferences.h>
#include <SerialHelper.h>
#include <TableHelper.h>
#include <nvs.h>
#include <nvs_flash.h>

#include <functional>
#include <vector>

// extern TaskManager taskMgr;

// Variable types
enum class CVarType { BOOL, INT8, UINT8, INT16, UINT16, INT32, UINT32, FLOAT, STRING, FUNCTION };

// Function pointer type for console functions
typedef void (*ConsoleFuncPtr)();
typedef std::function<void()>                           ConsoleFuncStd;
typedef std::function<void(const std::vector<String>&)> ConsoleFuncWithParams;

// Function parameter definition
struct ConsoleFuncParam {
  const char* name;
  String      defaultValue;

  // Check if this parameter has a default value
  bool hasDefault() const {
    return defaultValue.length() > 0;
  }
};

// Key binding definition
struct ConsoleBind {
  char   key;
  String command;
  bool   isBuiltIn;
};

// Simple variable definition for console
struct ConsoleVarDef {
  const char*                   name;
  CVarType                      type;
  void*                         ptr;       // Pointer to the actual variable or function
  uint16_t                      maxLength; // For strings only
  const char*                   description;
  ConsoleFuncStd                funcStd;        // For std::function storage
  ConsoleFuncWithParams         funcWithParams; // For functions with parameters
  std::vector<ConsoleFuncParam> params;         // Parameter definitions
  ConsoleFuncStd                setterCallback; // Optional callback after value change
  int32_t                       minValue;       // For integer types
  int32_t                       maxValue;       // For integer types
  float                         floatMin;       // For float types
  float                         floatMax;       // For float types
  bool                          hasMinMax;      // Whether min/max are set
  bool                          isPersistent;   // Whether to save to NVS
  char                          nvsKey[16];     // NVS key (max 15 chars + null)

  // Get value as string
  String getValueStr() const {
    switch (type) {
    case CVarType::BOOL:
      return *(bool*)ptr ? "true" : "false";
    case CVarType::INT8:
      return String(*(int8_t*)ptr);
    case CVarType::UINT8:
      return String(*(uint8_t*)ptr);
    case CVarType::INT16:
      return String(*(int16_t*)ptr);
    case CVarType::UINT16:
      return String(*(uint16_t*)ptr);
    case CVarType::INT32:
      return String(*(int32_t*)ptr);
    case CVarType::UINT32:
      return String(*(uint32_t*)ptr);
    case CVarType::FLOAT: {
      float val      = *(float*)ptr;
      float absVal   = abs(val);
      int   decimals = 0;
      if (absVal < 10)
        decimals = 3;
      else if (absVal < 100)
        decimals = 2;
      else if (absVal < 1000)
        decimals = 1;
      return String(val, decimals);
    }
    case CVarType::STRING:
      return String((char*)ptr);
    case CVarType::FUNCTION:
      return "";
    }
    return "";
  }

  // Get type name as string
  const char* getTypeName() const {
    switch (type) {
    case CVarType::BOOL:
      return "bool";
    case CVarType::INT8:
      return "int8";
    case CVarType::UINT8:
      return "uint8";
    case CVarType::INT16:
      return "int16";
    case CVarType::UINT16:
      return "uint16";
    case CVarType::INT32:
      return "int32";
    case CVarType::UINT32:
      return "uint32";
    case CVarType::FLOAT:
      return "float";
    case CVarType::STRING:
      return "string";
    case CVarType::FUNCTION:
      return "func";
    }
    return "unknown";
  }

  // Get function parameters as string (e.g., "(param1, param2=default)")
  String getParamsStr() const {
    if (type != CVarType::FUNCTION || params.size() == 0) {
      return "";
    }

    String result = "(";
    for (size_t i = 0; i < params.size(); i++) {
      if (i > 0) result += ", ";
      result += params[i].name;
      if (params[i].hasDefault()) {
        result += "=";
        result += params[i].defaultValue;
      }
    }
    result += ")";
    return result;
  }

  // Check if min/max are custom (not default for the type)
  bool hasCustomRange() const {
    if (!hasMinMax) return false;

    switch (type) {
    case CVarType::INT8:
      return minValue != INT8_MIN || maxValue != INT8_MAX;
    case CVarType::UINT8:
      return minValue != 0 || maxValue != UINT8_MAX;
    case CVarType::INT16:
      return minValue != INT16_MIN || maxValue != INT16_MAX;
    case CVarType::UINT16:
      return minValue != 0 || maxValue != UINT16_MAX;
    case CVarType::INT32:
      return minValue != INT32_MIN || maxValue != INT32_MAX;
    case CVarType::UINT32:
      return minValue != 0 || maxValue != INT32_MAX;
    case CVarType::FLOAT:
      return true;
    default:
      return false;
    }
  }

  // Get range string if custom
  String getRangeStr() const {
    if (!hasCustomRange()) return "";

    char buf[64];
    if (type == CVarType::FLOAT) {
      snprintf(buf, sizeof(buf), "(%.2f-%.2f)", floatMin, floatMax);
    }
    else {
      snprintf(buf, sizeof(buf), "(%d-%d)", minValue, maxValue);
    }
    return String(buf);
  }
};

class Console {
private:
  String     lineBuffer;
  String     lastCommand;          // Store last executed command
  String     inlineCompletion;     // Ghost text shown after cursor
  int        cursorPos        = 0; // Cursor position in lineBuffer
  uint32_t   lastKeypressTime = 0;
  bool       suggestionsShown = false;
  const char ESC              = 27;
  const char BACKSPACE        = 8;
  const char BACKSPACE_ALT    = 127;
  const char TAB              = 9;
  const char ENTER            = '\n';
  const char ENTER_ALT        = '\r';

  // ANSI escape sequence state
  bool     inEscapeSeq     = false;
  char     escapeBuffer[3] = {0};
  uint8_t  escapePos       = 0;
  uint32_t escapeStartTime = 0;

  std::vector<ConsoleVarDef> vars;
  Preferences                preferences;

  // Suggestion browsing state
  std::vector<String> currentSuggestionsList;
  int                 currentSuggestionIndex = -1;

public:
  uint32_t                 maxSuggestionsAuto = 10;
  std::vector<ConsoleBind> binds;

  String currentProfile = ""; // if empty variable changes will not be saved automatically

  Console() {
  }

  void begin() {
    loadBinds();
  }

  void setupCommandsDefault();
  void setupCommandsSort();

  // Add key binding
  void addBind(const char* key, const char* command, bool isBuiltIn = false) {
    if (!key || strlen(key) != 1) return;

    // Check if bind exists, replace if found
    for (auto& bind : binds) {
      if (bind.key == key[0]) {
        bind.command   = command;
        bind.isBuiltIn = isBuiltIn;
        return;
      }
    }
    // Add new bind
    binds.push_back({key[0], command, isBuiltIn});
  }

  // Parse command respecting quoted strings
  std::vector<String> parseCommand(const String& cmd) {
    std::vector<String> tokens;
    String              current = "";
    bool                inQuote = false;

    for (int i = 0; i < cmd.length(); i++) {
      char c = cmd[i];

      if (c == '"') {
        inQuote = !inQuote;
      }
      else if (c == ' ' && !inQuote) {
        if (current.length() > 0) {
          tokens.push_back(current);
          current = "";
        }
      }
      else {
        current += c;
      }
    }

    if (current.length() > 0) {
      tokens.push_back(current);
    }

    return tokens;
  }

  // Save user bindings to NVS
  void saveBinds() {
    preferences.begin(CFG_APP_CONSOLE_BINDINGS_NS, false);

    // Count non-built-in bindings
    int count = 0;
    for (const auto& bind : binds) {
      if (!bind.isBuiltIn) count++;
    }

    preferences.putInt("b_count", count);

    // Save each user binding as "key:command"
    int idx = 0;
    for (const auto& bind : binds) {
      if (!bind.isBuiltIn) {
        String entry = String(bind.key) + ":" + bind.command;
        String key   = "b_" + String(idx);
        preferences.putString(key.c_str(), entry);
        idx++;
      }
    }

    preferences.end();
  }

  // Load user bindings from NVS
  void loadBinds() {
    // Open in RW mode (false) to ensure namespace exists, avoiding "NOT_FOUND" error on first run
    if (!preferences.begin(CFG_APP_CONSOLE_BINDINGS_NS, false)) {
      SerialPrintf("Failed to open NVS namespace for console bindings\n");
      return;
    }

    int count = preferences.getInt("b_count", 0);

    for (int i = 0; i < count; i++) {
      String key   = "b_" + String(i);
      String entry = preferences.getString(key.c_str(), "");

      if (entry.length() > 0) {
        int colonPos = entry.indexOf(':');
        if (colonPos > 0) {
          char   bindKey = entry[0];
          String command = entry.substring(colonPos + 1);
          String keyStr  = String(bindKey);
          addBind(keyStr.c_str(), command.c_str(), false);
        }
      }
    }

    preferences.end();
  }

  // -- CONFIG PROFILES --------------------------------------------------------------------------

  // Check if profile exists using NVS iterator to avoid error logs from nvs_open
  bool hasProfile(String profile) {
    if (profile == CFG_APP_CONFIG_PROFILE_DEFAULT) return true;

    String targetNs = CFG_APP_CONFIG_PROFILE_PREFIX + profile;
    if (targetNs.length() > 15) targetNs = targetNs.substring(0, 15);

    nvs_iterator_t it  = NULL;
    esp_err_t      res = nvs_entry_find("nvs", NULL, NVS_TYPE_ANY, &it);
    if (res != ESP_OK || it == NULL) return false;

    bool found = false;
    while (it != NULL) {
      nvs_entry_info_t info;
      nvs_entry_info(it, &info);
      if (targetNs.equals(info.namespace_name)) {
        found = true;
        break;
      }
      if (nvs_entry_next(&it) != ESP_OK) break;
    }
    if (it != NULL) nvs_release_iterator(it);
    return found;
  }

  // Save current config to NVS profile. If empty profile name given will use currentProfile.
  bool configSave(String profile = "", bool silent = false) {
    if (profile.length() == 0) profile = currentProfile;
    if (profile.length() == 0) return false;

    // Save active profile to global settings
    // Preferences globalPrefs;
    // globalPrefs.begin(CFG_APP_CONFIG_NS, false);
    // globalPrefs.putString("profile", currentProfile);
    // globalPrefs.end();

    String ns = CFG_APP_CONFIG_PROFILE_PREFIX + profile;
    if (ns.length() > 15) ns = ns.substring(0, 15);

    if (!preferences.begin(ns.c_str(), false)) {
      if (!silent) {
        SerialPrintf({ConsoleColor::BrightRed}, "Error: Failed to open NVS namespace '%s'\n", ns.c_str());
      }
      return false;
    }

    if (vars.empty()) {
      if (!silent) SerialPrintf({ConsoleColor::BrightYellow}, "Warning: No variables registered to save.\n");
    }

    bool error = false;
    for (const auto& var : vars) {
      if (var.isPersistent && strlen(var.nvsKey) > 0) {
        size_t written = 0;
        switch (var.type) {
        case CVarType::BOOL:
          written = preferences.putBool(var.nvsKey, *(bool*)var.ptr);
          break;
        case CVarType::INT8:
          written = preferences.putChar(var.nvsKey, *(int8_t*)var.ptr);
          break;
        case CVarType::UINT8:
          written = preferences.putUChar(var.nvsKey, *(uint8_t*)var.ptr);
          break;
        case CVarType::INT16:
          written = preferences.putShort(var.nvsKey, *(int16_t*)var.ptr);
          break;
        case CVarType::UINT16:
          written = preferences.putUShort(var.nvsKey, *(uint16_t*)var.ptr);
          break;
        case CVarType::INT32:
          written = preferences.putInt(var.nvsKey, *(int32_t*)var.ptr);
          break;
        case CVarType::UINT32:
          written = preferences.putUInt(var.nvsKey, *(uint32_t*)var.ptr);
          break;
        case CVarType::FLOAT:
          written = preferences.putFloat(var.nvsKey, *(float*)var.ptr);
          break;
        case CVarType::STRING:
          written = preferences.putString(var.nvsKey, (char*)var.ptr);
          break;
        default:
          break;
        }
        if (written == 0) {
          error = true;
          if (!silent) SerialPrintf({ConsoleColor::BrightRed}, "Error: Failed to write key '%s'\n", var.nvsKey);
        }
      }
    }
    preferences.end();
    if (!silent) {
      if (error) {
        SerialPrintf({ConsoleColor::BrightRed}, "Config saved with ERRORS to profile '%s'\n", profile.c_str());
      }
      else {
        SerialPrintf({ConsoleColor::BrightGreen}, "Config saved to profile '%s'\n", profile.c_str());
      }
    }
    return true;
  }

  // Load current config from NVS profile. if setAsActive is true will set currentProfile to the loaded profile
  // (so that changes in vars will be automatically saved by console)
  bool configLoad(String profile, bool setAsActive = true, bool silent = false) {
    if (profile.length() == 0) return false;

    // Check if profile exists using low-level API to avoid error logs
    if (profile != CFG_APP_CONFIG_PROFILE_DEFAULT && !hasProfile(profile)) {
      SerialPrintf({ConsoleColor::BrightRed}, "Error: Profile '%s' not found\n", profile.c_str());
      return false;
    }

    String ns = CFG_APP_CONFIG_PROFILE_PREFIX + profile;
    if (ns.length() > 15) ns = ns.substring(0, 15);

    // Open in RW mode to avoid "NOT_FOUND" error if namespace doesn't exist
    // This will create the namespace if it's missing, which is fine for a default profile
    preferences.begin(ns.c_str(), false);

    for (auto& var : vars) {
      if (var.isPersistent && strlen(var.nvsKey) > 0) {
        if (!preferences.isKey(var.nvsKey)) continue;

        switch (var.type) {
        case CVarType::BOOL:
          *(bool*)var.ptr = preferences.getBool(var.nvsKey, *(bool*)var.ptr);
          break;
        case CVarType::INT8:
          *(int8_t*)var.ptr = preferences.getChar(var.nvsKey, *(int8_t*)var.ptr);
          break;
        case CVarType::UINT8:
          *(uint8_t*)var.ptr = preferences.getUChar(var.nvsKey, *(uint8_t*)var.ptr);
          break;
        case CVarType::INT16:
          *(int16_t*)var.ptr = preferences.getShort(var.nvsKey, *(int16_t*)var.ptr);
          break;
        case CVarType::UINT16:
          *(uint16_t*)var.ptr = preferences.getUShort(var.nvsKey, *(uint16_t*)var.ptr);
          break;
        case CVarType::INT32:
          *(int32_t*)var.ptr = preferences.getInt(var.nvsKey, *(int32_t*)var.ptr);
          break;
        case CVarType::UINT32:
          *(uint32_t*)var.ptr = preferences.getUInt(var.nvsKey, *(uint32_t*)var.ptr);
          break;
        case CVarType::FLOAT:
          *(float*)var.ptr = preferences.getFloat(var.nvsKey, *(float*)var.ptr);
          break;
        case CVarType::STRING: {
          String val = preferences.getString(var.nvsKey, (char*)var.ptr);
          strncpy((char*)var.ptr, val.c_str(), var.maxLength);
          ((char*)var.ptr)[var.maxLength - 1] = 0;
          break;
        }
        default:
          break;
        }
        if (var.setterCallback) {
          var.setterCallback();
        }
      }
    }
    preferences.end();
    if (!silent) {
      SerialPrintf({ConsoleColor::BrightGreen}, "Config loaded from profile '%s'\n", profile.c_str());
    }
    if (setAsActive) currentProfile = profile;
    return true;
  }

  // Remove variables starting with prefix
  void removeVarsByPrefix(const char* prefix) {
    if (!prefix || strlen(prefix) == 0) return;

    // Use erase-remove idiom
    vars.erase(std::remove_if(vars.begin(), vars.end(),
                              [prefix](const ConsoleVarDef& var) {
                                return String(var.name).startsWith(prefix);
                              }),
               vars.end());
  }

  // Register variables (simple overloads for each type)
  void addVar(const char* name, bool* ptr, const char* desc = "", const char* nvsKey = nullptr,
              ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name, CVarType::BOOL, (void*)ptr, 0,     desc,  nullptr, nullptr, {}, setter, 0,
                         0,    0.0f,           0.0f,       false, false, {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, int8_t* ptr, const char* desc = "", const char* nvsKey = nullptr,
              int32_t minVal = INT8_MIN, int32_t maxVal = INT8_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::INT8, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,         maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, uint8_t* ptr, const char* desc = "", const char* nvsKey = nullptr, int32_t minVal = 0,
              int32_t maxVal = UINT8_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::UINT8, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,          maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, int16_t* ptr, const char* desc = "", const char* nvsKey = nullptr,
              int32_t minVal = INT16_MIN, int32_t maxVal = INT16_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::INT16, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,          maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, uint16_t* ptr, const char* desc = "", const char* nvsKey = nullptr, int32_t minVal = 0,
              int32_t maxVal = UINT16_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::UINT16, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,           maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, int32_t* ptr, const char* desc = "", const char* nvsKey = nullptr,
              int32_t minVal = INT32_MIN, int32_t maxVal = INT32_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::INT32, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,          maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, uint32_t* ptr, const char* desc = "", const char* nvsKey = nullptr, int32_t minVal = 0,
              int32_t maxVal = INT32_MAX, ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name,   CVarType::UINT32, (void*)ptr, 0,    desc, nullptr, nullptr, {},
                         setter, minVal,           maxVal,     0.0f, 0.0f, true,    false,   {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, float* ptr, const char* desc = "", const char* nvsKey = nullptr,
              ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name, CVarType::FLOAT, (void*)ptr, 0,  desc, nullptr, nullptr, {}, setter, 0, 0, 0.0f,
                         0.0f, false,           false,      {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  void addVar(const char* name, float* ptr, const char* desc, const char* nvsKey, float minVal, float maxVal,
              ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {name, CVarType::FLOAT, (void*)ptr, 0,    desc,  nullptr, nullptr, {}, setter, 0,
                         0,    minVal,          maxVal,     true, false, {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  // For C-style strings (char array)
  void addVar(const char* name, char* ptr, uint16_t maxLen, const char* desc = "", const char* nvsKey = nullptr,
              ConsoleFuncStd setter = nullptr) {
    ConsoleVarDef def = {
      name, CVarType::STRING, (void*)ptr, maxLen, desc, nullptr, nullptr, {}, setter, 0, 0, 0.0f, 0.0f, false, false,
      {0}};
    if (nvsKey) {
      if (strlen(nvsKey) > 15) {
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightRed}, "Error: NVS key '%s' too long (max 15)\n", nvsKey);
      }
      else {
        def.isPersistent = true;
        strcpy(def.nvsKey, nvsKey);
      }
    }
    vars.push_back(def);
  }

  // // For etl::string<N> - extract the underlying buffer
  // template <size_t N>
  // void addVar(const char *name, etl::string<N> *ptr, const char *desc = "") {
  //   // etl::string has internal buffer accessible via data()
  //   vars.push_back({name, CVarType::STRING, (void *)ptr->data(), (uint16_t)N, desc});
  // }

  // For regular function pointers (commands)
  void addFunctionPtr(const char* name, ConsoleFuncPtr func, const char* desc = "") {
    vars.push_back(
      {name, CVarType::FUNCTION, (void*)func, 0, desc, nullptr, nullptr, {}, nullptr, 0, 0, 0.0f, 0.0f, false});
  }

  // For std::function (supports lambdas and member functions)
  void addFunction(const char* name, ConsoleFuncStd func, const char* desc = "") {
    ConsoleVarDef def = {name, CVarType::FUNCTION, nullptr, 0, desc, func, nullptr, {}, nullptr, 0, 0, 0.0f, 0.0f,
                         false};
    vars.push_back(def);
  }

  // For functions with parameters
  void addFunctionWithParams(const char* name, ConsoleFuncWithParams func, std::vector<ConsoleFuncParam> params,
                             const char* desc = "") {
    ConsoleVarDef def = {name, CVarType::FUNCTION, nullptr, 0, desc, nullptr, func, params, nullptr, 0, 0, 0.0f, 0.0f,
                         false};
    vars.push_back(def);
  }

  // To be called periodically in loop() of some sort
  void handleInput() {
    // Check for ESC timeout before reading new chars
    if (inEscapeSeq && (millis() - escapeStartTime) > 50 && escapePos == 0) {
      // Timeout - treat as real ESC key press (exit console)
      lineBuffer = "";
      cursorPos  = 0;
      SerialPrint("\r");     // Move to beginning of line
      SerialPrint("\033[K"); // Clear to end of line
      // SerialPrint("\n");      // Extra newline after exiting console - REMOVED as per user
      // request

      inEscapeSeq = false;
      escapePos   = 0;
    }

    // Read available characters from Serial
    while (Serial.available()) {
      char c = Serial.read();
      handleChar(c);

      // Shortcuts
      if (lineBuffer == "[") {
        SerialPrint("\b \b");
        SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightGreen}, "Tasks:\n");
        // taskMgr.PrintStatsNew();

        lineBuffer = "";
        cursorPos  = 0;
      }
    }

    // Show suggestions after 600ms idle
    if (!suggestionsShown && lineBuffer.length() > 0) {
      if ((millis() - lastKeypressTime) >= 500) {
        showSuggestions(maxSuggestionsAuto); // suggestionsShown=true internally
      }
    }
  }

private:
  void handleChar(char c) {
    lastKeypressTime = millis();
    // suggestionsShown = false; // Moved to specific handlers

    // Handle Tilde (Open console / Ignore)
    if (c == '`') {
      if (lineBuffer.length() == 0) {
        showPrompt();
      }
      return;
    }

    // Handle ANSI escape sequences (arrow keys)
    if (inEscapeSeq) {
      escapeBuffer[escapePos++] = c;

      // Check if sequence is complete (need at least 2 chars: [ and letter)
      if (escapePos >= 2) {
        // Arrow Up: ESC [ A
        if (escapeBuffer[0] == '[' && escapeBuffer[1] == 'A') {
          if (lineBuffer.length() == 0) {
            // Restore last command
            if (lastCommand.length() > 0) {
              lineBuffer = lastCommand;
              cursorPos  = lineBuffer.length();

              // Clear line and redraw prompt with last command
              SerialPrint("\r");     // Move to beginning of line
              SerialPrint("\033[K"); // Clear to end of line
              showPrompt();
              suggestionsShown = false;
            }
          }
          else {
            // Browse suggestions
            if (currentSuggestionsList.size() > 0) {
              currentSuggestionIndex--;
              if (currentSuggestionIndex < 0) currentSuggestionIndex = currentSuggestionsList.size() - 1;

              lineBuffer = currentSuggestionsList[currentSuggestionIndex];
              cursorPos  = lineBuffer.length();
              SerialPrint("\r");     // Move to beginning of line
              SerialPrint("\033[K"); // Clear to end of line
              showPrompt();
              suggestionsShown = true; // Suppress new search
            }
          }
        }
        // Arrow Down: ESC [ B - clear buffer
        else if (escapeBuffer[0] == '[' && escapeBuffer[1] == 'B') {
          if (lineBuffer.length() == 0) {
            lineBuffer = "";
            cursorPos  = 0;
            SerialPrint("\r");     // Move to beginning of line
            SerialPrint("\033[K"); // Clear to end of line
            showPrompt();
            suggestionsShown = false;
          }
          else {
            // Browse suggestions
            if (currentSuggestionsList.size() > 0) {
              currentSuggestionIndex++;
              if (currentSuggestionIndex >= (int)currentSuggestionsList.size()) currentSuggestionIndex = 0;

              lineBuffer = currentSuggestionsList[currentSuggestionIndex];
              cursorPos  = lineBuffer.length();
              SerialPrint("\r");     // Move to beginning of line
              SerialPrint("\033[K"); // Clear to end of line
              showPrompt();
              suggestionsShown = true; // Suppress new search
            }
          }
        }
        // Arrow Right: ESC [ C
        else if (escapeBuffer[0] == '[' && escapeBuffer[1] == 'C') {
          if (cursorPos < lineBuffer.length()) {
            cursorPos++;
            SerialPrint("\033[C"); // Move cursor right
          }
        }
        // Arrow Left: ESC [ D
        else if (escapeBuffer[0] == '[' && escapeBuffer[1] == 'D') {
          if (cursorPos > 0) {
            cursorPos--;
            SerialPrint("\033[D"); // Move cursor left
          }
        }

        // Reset escape sequence state
        inEscapeSeq     = false;
        escapePos       = 0;
        escapeBuffer[0] = escapeBuffer[1] = escapeBuffer[2] = 0;
      }
      return;
    }

    // Handle special keys
    if (c == ESC) {
      // Start of escape sequence
      inEscapeSeq     = true;
      escapePos       = 0;
      escapeStartTime = millis();
      return;
    }

    if (c == BACKSPACE || c == BACKSPACE_ALT) {
      suggestionsShown = false;
      currentSuggestionsList.clear();

      if (cursorPos > 0) {
        // Remove character at cursor position
        lineBuffer.remove(cursorPos - 1, 1);
        cursorPos--;

        // Clear line and redraw prompt
        SerialPrint("\r");     // Move to beginning of line
        SerialPrint("\033[K"); // Clear to end of line (ANSI escape)
        showPrompt();

        // Move cursor back to position
        int moveBack = lineBuffer.length() - cursorPos;
        for (int i = 0; i < moveBack; i++) {
          SerialPrint("\033[D");
        }
      }
      return;
    }

    if (c == ENTER || c == ENTER_ALT) {
      suggestionsShown = false;
      currentSuggestionsList.clear();

      if (lineBuffer.length() > 0) {
        SerialPrint("\n");

        // Store command in history
        lastCommand = lineBuffer;

        // Check if it's a compound command (contains ';')
        if (lineBuffer.indexOf(';') >= 0) {
          executeCompoundCommand(lineBuffer);
          // // Always continue after compound command
          // lineBuffer = "";
          // cursorPos = 0;
          // showPrompt();
        }
        else {
          bool shouldContinue = executeSingleCommand(lineBuffer);
          lineBuffer          = "";
          cursorPos           = 0;
          if (shouldContinue) {
            showPrompt();
          }
          return;
        }

        lineBuffer = "";
        cursorPos  = 0;
      }
      // Empty buffer - do nothing (stay on current prompt)
      return;
    }

    if (c == TAB) {
      suggestionsShown = false;
      // Clear inline ghost text before handling completion
      clearInlineCompletion();
      handleTabCompletion();
      return;
    }

    // Regular character - add to buffer at cursor position
    if (c >= 32 && c < 127) { // Printable ASCII
      suggestionsShown = false;
      currentSuggestionsList.clear();

      // Check if this character matches a bind BEFORE adding to buffer
      // Only check bindings if the buffer is empty (first character)
      if (lineBuffer.length() == 0) {
        for (const auto& bind : binds) {
          if (bind.key == c) {
            // Execute bound command silently and immediately
            if (bind.command.indexOf(';') >= 0) {
              executeCompoundCommand(bind.command, false);
            }
            else {
              executeSingleCommand(bind.command, false);
            }
            // Don't add character to buffer, don't show anything
            return;
          }
        }
      }

      // Insert at cursor position
      String before = lineBuffer.substring(0, cursorPos);
      String after  = lineBuffer.substring(cursorPos);
      lineBuffer    = before + String(c) + after;
      cursorPos++;

      // Clear line and redraw prompt with new character
      SerialPrint("\r");     // Move to beginning of line
      SerialPrint("\033[K"); // Clear to end of line (ANSI escape)
      showPrompt();

      // Move cursor back to position
      int moveBack = lineBuffer.length() - cursorPos;
      for (int i = 0; i < moveBack; i++) {
        SerialPrint("\033[D");
      }
    }
  }

  void showPrompt() {
    // Show prompt with current line buffer
    SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite}, " > %s", lineBuffer.c_str());

    // Show inline ghost text completion
    showInlineCompletion();
  }

  void clearInlineCompletion() {
    // Erase the inline completion text from terminal
    if (inlineCompletion.length() > 0) {
      for (size_t i = 0; i < inlineCompletion.length(); i++) {
        SerialPrint("\b \b");
      }
      inlineCompletion = "";
    }
  }

  String getLastCommandPrefix() {
    int    lastSemi = lineBuffer.lastIndexOf(';');
    String prefix   = (lastSemi == -1) ? lineBuffer : lineBuffer.substring(lastSemi + 1);
    while (prefix.length() > 0 && prefix.charAt(0) == ' ')
      prefix.remove(0, 1);
    return prefix;
  }

  void showInlineCompletion() {
    // Only show inline completion when cursor is at end of input
    if (cursorPos != lineBuffer.length()) {
      return;
    }

    String searchPrefix = getLastCommandPrefix();

    // Find longest common prefix among all matches
    std::vector<String> matches;
    for (auto& var : vars) {
      String varName = var.name;
      if (varName.startsWith(searchPrefix)) {
        matches.push_back(varName);
      }
    }

    if (matches.size() == 0) {
      return;
    }

    // Find common prefix
    String commonPrefix = matches[0];
    for (size_t i = 1; i < matches.size(); i++) {
      int minLen = min(commonPrefix.length(), matches[i].length());
      int j      = 0;
      while (j < minLen && commonPrefix[j] == matches[i][j]) {
        j++;
      }
      commonPrefix = commonPrefix.substring(0, j);
    }

    // Get the part after what user typed
    if (commonPrefix.length() > searchPrefix.length()) {
      inlineCompletion = commonPrefix.substring(searchPrefix.length());

      // Print in dim gray (grayed out)
      SerialSetColor(ConsoleColor::BrightBlack);
      SerialPrint(inlineCompletion.c_str());
      SerialResetColor();

      // Move cursor back to end of user input
      for (size_t i = 0; i < inlineCompletion.length(); i++) {
        SerialPrint("\b");
      }
    }
  }

  void showSuggestions(uint32_t maxShow = 0) {
    suggestionsShown = true;
    // SerialPrint("\r");      // Move to beginning of line
    // SerialPrint("\033[K");  // Clear to end of line (ANSI escape)
    SerialPrint("\n\n");

    // Extract search term (stop at space or =)
    String searchTerm = getLastCommandPrefix();
    int    splitIdx   = -1;
    for (int i = 0; i < searchTerm.length(); i++) {
      char c = searchTerm[i];
      if (c == ' ' || c == '=') {
        splitIdx = i;
        break;
      }
    }
    if (splitIdx >= 0) {
      searchTerm = searchTerm.substring(0, splitIdx);
    }

    // Find matching variables
    std::vector<ConsoleVarDef*> matches;
    currentSuggestionsList.clear();
    currentSuggestionIndex = -1;

    for (auto& var : vars) {
      String varName = var.name;
      if (varName.startsWith(searchTerm)) {
        matches.push_back(&var);
        currentSuggestionsList.push_back(varName);
      }
    }

    if (matches.size() > 0) {
      // Find longest name, type, and value for alignment
      size_t maxNameLen   = 0;
      size_t maxValLen    = 0; // For variables: (value)
      size_t maxTypeLen   = 0; // For variables: (type)
      size_t maxParamsLen = 0; // For functions: (params)

      size_t displayCount = (maxShow > 0 && maxShow < matches.size()) ? maxShow : matches.size();

      for (size_t i = 0; i < displayCount; i++) {
        // Name
        size_t len = strlen(matches[i]->name);
        if (len > maxNameLen) maxNameLen = len;

        if (matches[i]->type == CVarType::FUNCTION) {
          String params = "()" + matches[i]->getParamsStr();
          if (params.length() > maxParamsLen) maxParamsLen = params.length();
        }
        else {
          // Variable
          String val  = matches[i]->getValueStr();
          size_t vLen = val.length() + 2; // (val)
          if (vLen > maxValLen) maxValLen = vLen;

          size_t tLen = strlen(matches[i]->getTypeName()) + 2; // (type)
          if (tLen > maxTypeLen) maxTypeLen = tLen;
        }
      }

      // Calculate the total width needed for the middle section
      // Variables need: maxTypeLen + maxValLen
      // Functions need: maxParamsLen
      size_t varsMiddleWidth = maxTypeLen + maxValLen;
      size_t middleWidth     = (varsMiddleWidth > maxParamsLen) ? varsMiddleWidth : maxParamsLen;

      SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite}, "Suggestions:\n");
      for (size_t i = 0; i < displayCount; i++) {
        auto*  var    = matches[i];
        String value  = var->getValueStr();
        String params = "()" + var->getParamsStr();

        // Print name in italic
        if (var->isPersistent) {
          SerialSetColor({ConsoleColor::BrightCyan});
        }
        else {
          SerialSetColor(ConsoleColor::BrightWhite);
        }
        SerialPrintf("  %-*s  ", maxNameLen, var->name);

        if (var->type == CVarType::FUNCTION) {
          // Function: Print params spanning the middle section
          SerialResetColor(); // Not italic, just normal white/gray
          SerialPrintf("%-*s", middleWidth, params.c_str());
        }
        else {
          // Variable: Print (Type) then (Value)
          SerialSetColor(ConsoleColor::BrightBlack);
          char typeStr[64];
          snprintf(typeStr, sizeof(typeStr), "(%s)", var->getTypeName());
          SerialPrintf("%-*s", maxTypeLen, typeStr);

          SerialResetColor();
          char valueStr[64];
          snprintf(valueStr, sizeof(valueStr), "(%s)", value.c_str());

          // Calculate remaining padding to align description
          // We printed maxTypeLen + valueStr length
          // We need to reach middleWidth
          size_t printedLen = strlen(valueStr);
          size_t padding    = 0;
          if (middleWidth > (maxTypeLen + printedLen)) {
            padding = middleWidth - (maxTypeLen + printedLen);
          }

          SerialPrint(valueStr);
          for (size_t k = 0; k < padding; k++)
            SerialPrint(" ");
        }

        // Print description if available (italic gray)
        SerialResetColor();

        if (var->isPersistent || strlen(var->description) > 0) {
          if (var->isPersistent) {
            SerialSetColor({ConsoleColor::Italic, ConsoleColor::Cyan});
            // SerialPrint("  (PERSISTENT)");
            SerialPrint(" ");
          }

          if (strlen(var->description) > 0) {
            SerialSetColor({ConsoleColor::Italic, ConsoleColor::BrightBlack});
            SerialPrintf("%s%s", var->isPersistent ? " " : "  ", var->description);
          }

          // Append range if it's custom (not default for type)
          String rangeStr = var->getRangeStr();
          if (rangeStr.length() > 0) {
            SerialSetColor({ConsoleColor::Italic, ConsoleColor::BrightBlack});
            SerialPrintf(" %s", rangeStr.c_str());
          }
        }
        SerialResetColor();
        SerialPrint("\n");
      }

      // Show "and X more..." if truncated
      if (maxShow > 0 && matches.size() > maxShow) {
        SerialPrintf(ConsoleColor::BrightBlack, "  ... and %d more (press TAB to see all)\n", matches.size() - maxShow);
      }
    }
    else {
      SerialPrint("(no matches)\n");
    }

    SerialPrint("\n"); // Empty line instead of help text

    SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite}, " > %s", lineBuffer.c_str());

    // Show inline completion after the prompt
    showInlineCompletion();
  }

  void handleTabCompletion() {
    // 1. Separate the line into parts to handle compound commands separately
    int lastSemi = lineBuffer.lastIndexOf(';');
    // textBefore includes the semicolon
    String textBefore = (lastSemi == -1) ? "" : lineBuffer.substring(0, lastSemi + 1);
    // incompleteCommand is everything after the last semicolon
    String incompleteCommand = (lastSemi == -1) ? lineBuffer : lineBuffer.substring(lastSemi + 1);

    // 2. Separate leading whitespace from the actual search term
    String whitespacePrefix = "";
    String searchPrefix     = incompleteCommand;

    while (searchPrefix.length() > 0 && searchPrefix.charAt(0) == ' ') {
      whitespacePrefix += " ";
      searchPrefix.remove(0, 1);
    }

    // 3. Find matches based on searchPrefix
    std::vector<String> matches;
    for (auto& var : vars) {
      String varName = var.name;
      if (varName.startsWith(searchPrefix)) {
        matches.push_back(varName);
      }
    }

    if (matches.size() == 0) {
      return; // No matches, do nothing
    }

    String completion = "";

    if (matches.size() == 1) {
      // Single match - autocomplete fully
      completion = matches[0];
    }
    else {
      // Multiple matches - find longest common prefix
      String commonPrefix = matches[0];
      for (size_t i = 1; i < matches.size(); i++) {
        int minLen = min(commonPrefix.length(), matches[i].length());
        int j      = 0;
        while (j < minLen && commonPrefix[j] == matches[i][j]) {
          j++;
        }
        commonPrefix = commonPrefix.substring(0, j);
      }
      completion = commonPrefix;
    }

    // 4. detailed check: apply completion if it extends what we have
    if (completion.length() > searchPrefix.length()) {
      // Reconstruct the line buffer
      lineBuffer = textBefore + whitespacePrefix + completion;
      cursorPos  = lineBuffer.length();

      // Redraw entire prompt with new text
      SerialPrint("\r");     // Move to beginning of line
      SerialPrint("\033[K"); // Clear to end of line
      showPrompt();
    }

    // After completion, show all suggestions if there are multiple matches
    if (matches.size() > 1) {
      showSuggestions(0);
    }
  }

  void executeCompoundCommand(const String& fullCmd, bool silent = false) {
    // Split by semicolon respecting quotes
    std::vector<String> commands;
    String              current = "";
    bool                inQuote = false;

    for (int i = 0; i < fullCmd.length(); i++) {
      char c = fullCmd[i];
      if (c == '"') {
        inQuote = !inQuote;
        current += c;
      }
      else if (c == ';' && !inQuote) {
        current.trim();
        if (current.length() > 0) {
          commands.push_back(current);
        }
        current = "";
      }
      else {
        current += c;
      }
    }
    current.trim();
    if (current.length() > 0) {
      commands.push_back(current);
    }

    if (commands.size() == 0) return;

    // If there is only a single command, just execute it normally
    if (commands.size() == 1) {
      executeSingleCommand(commands[0], silent);
      return;
    }

    // Print header only if not silent
    if (!silent) {
      SerialPrintf({ConsoleColor::Bold, ConsoleColor::BrightWhite}, "\nExecuting compound command:\n");
    }

    // Execute each command
    for (const String& cmd : commands) {
      if (!silent) {
        SerialPrintf(ConsoleColor::White, " -%s\n ", cmd.c_str());
      }
      executeSingleCommand(cmd, silent);
    }
  }

  bool executeSingleCommand(const String& cmd, bool silent = false) {
    std::vector<String> tokens = parseCommand(cmd);
    if (tokens.empty()) return true;

    String targetName   = tokens[0];
    String op           = "";
    String valueStr     = "";
    bool   isAssignment = false;

    // Check for assignment operators in the first token
    int opPos = -1;
    if ((opPos = targetName.indexOf("+=")) > 0)
      op = "+=";
    else if ((opPos = targetName.indexOf("-=")) > 0)
      op = "-=";
    else if ((opPos = targetName.indexOf("*=")) > 0)
      op = "*=";
    else if ((opPos = targetName.indexOf("/=")) > 0)
      op = "/=";
    else if ((opPos = targetName.indexOf("=")) > 0)
      op = "=";

    if (opPos > 0) {
      valueStr     = targetName.substring(opPos + op.length());
      targetName   = targetName.substring(0, opPos);
      isAssignment = true;
      if (valueStr.length() == 0 && tokens.size() > 1) {
        valueStr = tokens[1];
      }
    }
    else if (tokens.size() >= 2) {
      String second = tokens[1];
      if (second == "=" || second == "+=" || second == "-=" || second == "*=" || second == "/=") {
        op           = second;
        isAssignment = true;
        if (tokens.size() >= 3) valueStr = tokens[2];
      }
      else if (second.startsWith("+=")) {
        op           = "+=";
        valueStr     = second.substring(2);
        isAssignment = true;
      }
      else if (second.startsWith("-=")) {
        op           = "-=";
        valueStr     = second.substring(2);
        isAssignment = true;
      }
      else if (second.startsWith("*=")) {
        op           = "*=";
        valueStr     = second.substring(2);
        isAssignment = true;
      }
      else if (second.startsWith("/=")) {
        op           = "/=";
        valueStr     = second.substring(2);
        isAssignment = true;
      }
      else if (second.startsWith("=")) {
        op           = "=";
        valueStr     = second.substring(1);
        isAssignment = true;
      }
    }

    ConsoleVarDef* targetVar = nullptr;
    for (auto& var : vars) {
      if (String(var.name) == targetName) {
        targetVar = &var;
        break;
      }
    }

    if (targetVar) {
      if (targetVar->type == CVarType::FUNCTION) {
        std::vector<String> args;
        for (size_t i = 1; i < tokens.size(); i++)
          args.push_back(tokens[i]);

        if (targetVar->funcWithParams) {
          while (args.size() < targetVar->params.size()) {
            int idx = args.size();
            if (targetVar->params[idx].hasDefault()) {
              args.push_back(targetVar->params[idx].defaultValue);
            }
            else {
              SerialPrintf(ConsoleColor::BrightRed, "Error: Missing required parameter '%s'\n",
                           targetVar->params[idx].name);
              return true;
            }
          }
          if (args.size() > targetVar->params.size()) {
            SerialPrintf(ConsoleColor::BrightRed, "Error: Too many parameters (expected %d, got %d)\n",
                         targetVar->params.size(), args.size());
            return true;
          }
          targetVar->funcWithParams(args);
        }
        else if (targetVar->funcStd) {
          targetVar->funcStd();
        }
        else {
          ConsoleFuncPtr func = (ConsoleFuncPtr)targetVar->ptr;
          func();
        }
        return false;
      }

      if (!isAssignment && tokens.size() >= 2) {
        op           = "=";
        valueStr     = tokens[1];
        isAssignment = true;
      }

      if (isAssignment) {
        bool success = false;
        switch (targetVar->type) {
        case CVarType::BOOL:
          if (op != "=") {
            SerialPrintf(ConsoleColor::BrightRed, "Error: Compound operators not supported for BOOL\n");
          }
          else if (valueStr == "true" || valueStr == "1") {
            *(bool*)targetVar->ptr = true;
            success                = true;
          }
          else if (valueStr == "false" || valueStr == "0") {
            *(bool*)targetVar->ptr = false;
            success                = true;
          }
          else if (valueStr.equalsIgnoreCase("toggle")) {
            bool* ptr = (bool*)targetVar->ptr;
            *ptr      = !*ptr;
            success   = true;
          }
          else {
            SerialPrintf(ConsoleColor::BrightRed, "Error: Invalid boolean value (use true/false, 1/0 or toggle)\n");
          }
          break;
        case CVarType::INT8:
        case CVarType::UINT8:
        case CVarType::INT16:
        case CVarType::UINT16:
        case CVarType::INT32:
        case CVarType::UINT32: {
          int32_t current = 0;
          if (targetVar->type == CVarType::INT8)
            current = *(int8_t*)targetVar->ptr;
          else if (targetVar->type == CVarType::UINT8)
            current = *(uint8_t*)targetVar->ptr;
          else if (targetVar->type == CVarType::INT16)
            current = *(int16_t*)targetVar->ptr;
          else if (targetVar->type == CVarType::UINT16)
            current = *(uint16_t*)targetVar->ptr;
          else if (targetVar->type == CVarType::INT32)
            current = *(int32_t*)targetVar->ptr;
          else if (targetVar->type == CVarType::UINT32)
            current = *(uint32_t*)targetVar->ptr;

          int32_t operand = valueStr.toInt();
          int32_t result  = current;

          if (op == "=")
            result = operand;
          else if (op == "+=")
            result += operand;
          else if (op == "-=")
            result -= operand;
          else if (op == "*=")
            result *= operand;
          else if (op == "/=") {
            if (operand == 0) {
              if (!silent) SerialPrintf(ConsoleColor::BrightRed, "Error: Division by zero\n");
              return true;
            }
            result /= operand;
          }

          int32_t minLimit = INT32_MIN;
          int32_t maxLimit = INT32_MAX;
          if (targetVar->type == CVarType::INT8) {
            minLimit = INT8_MIN;
            maxLimit = INT8_MAX;
          }
          else if (targetVar->type == CVarType::UINT8) {
            minLimit = 0;
            maxLimit = UINT8_MAX;
          }
          else if (targetVar->type == CVarType::INT16) {
            minLimit = INT16_MIN;
            maxLimit = INT16_MAX;
          }
          else if (targetVar->type == CVarType::UINT16) {
            minLimit = 0;
            maxLimit = UINT16_MAX;
          }

          if (targetVar->hasMinMax) {
            if (targetVar->minValue > minLimit) minLimit = targetVar->minValue;
            if (targetVar->maxValue < maxLimit) maxLimit = targetVar->maxValue;
          }

          if (op == "=") {
            if (result < minLimit || result > maxLimit) {
              SerialPrintf(ConsoleColor::BrightRed, "Error: Value out of range [%d, %d]\n", minLimit, maxLimit);
              return true;
            }
          }
          else {
            if (result < minLimit) result = minLimit;
            if (result > maxLimit) result = maxLimit;
          }

          if (targetVar->type == CVarType::INT8)
            *(int8_t*)targetVar->ptr = (int8_t)result;
          else if (targetVar->type == CVarType::UINT8)
            *(uint8_t*)targetVar->ptr = (uint8_t)result;
          else if (targetVar->type == CVarType::INT16)
            *(int16_t*)targetVar->ptr = (int16_t)result;
          else if (targetVar->type == CVarType::UINT16)
            *(uint16_t*)targetVar->ptr = (uint16_t)result;
          else if (targetVar->type == CVarType::INT32)
            *(int32_t*)targetVar->ptr = (int32_t)result;
          else if (targetVar->type == CVarType::UINT32)
            *(uint32_t*)targetVar->ptr = (uint32_t)result;
          success = true;
        } break;
        case CVarType::FLOAT: {
          float current = *(float*)targetVar->ptr;
          float operand = valueStr.toFloat();
          float result  = current;

          if (op == "=")
            result = operand;
          else if (op == "+=")
            result += operand;
          else if (op == "-=")
            result -= operand;
          else if (op == "*=")
            result *= operand;
          else if (op == "/=") {
            if (operand == 0) {
              if (!silent) SerialPrintf(ConsoleColor::BrightRed, "Error: Division by zero\n");
              return true;
            }
            result /= operand;
          }

          float minLimit = -3.4028235E+38;
          float maxLimit = 3.4028235E+38;
          if (targetVar->hasMinMax) {
            minLimit = targetVar->floatMin;
            maxLimit = targetVar->floatMax;
          }

          if (op == "=") {
            if (result < minLimit || result > maxLimit) {
              SerialPrintf(ConsoleColor::BrightRed, "Error: Value out of range [%f, %f]\n", minLimit, maxLimit);
              return true;
            }
          }
          else {
            if (result < minLimit) result = minLimit;
            if (result > maxLimit) result = maxLimit;
          }
          *(float*)targetVar->ptr = result;
          success                 = true;
        } break;
        case CVarType::STRING:
          if (op != "=") {
            SerialPrintf(ConsoleColor::BrightRed, "Error: Compound operators not supported for STRING\n");
          }
          else {
            char* strPtr = (char*)targetVar->ptr;
            if (valueStr.length() < targetVar->maxLength) {
              strcpy(strPtr, valueStr.c_str());
              success = true;
            }
            else {
              SerialPrintf(ConsoleColor::BrightRed, "Error: String too long (max %d chars)\n",
                           targetVar->maxLength - 1);
            }
          }
          break;
        case CVarType::FUNCTION:
          SerialPrintf(ConsoleColor::BrightRed, "Error: Cannot assign value to function\n");
          break;
        }

        if (success) {
          if (!silent)
            SerialPrintf(ConsoleColor::BrightGreen, "%s = %s\n", targetVar->name, targetVar->getValueStr().c_str());

          // Auto-save if persistent
          if (targetVar->isPersistent && strlen(targetVar->nvsKey) > 0 && currentProfile.length() > 0) {
            String ns = CFG_APP_CONFIG_PROFILE_PREFIX + currentProfile;
            if (ns.length() > 15) ns = ns.substring(0, 15);
            preferences.begin(ns.c_str(), false);
            switch (targetVar->type) {
            case CVarType::BOOL:
              preferences.putBool(targetVar->nvsKey, *(bool*)targetVar->ptr);
              break;
            case CVarType::INT8:
              preferences.putChar(targetVar->nvsKey, *(int8_t*)targetVar->ptr);
              break;
            case CVarType::UINT8:
              preferences.putUChar(targetVar->nvsKey, *(uint8_t*)targetVar->ptr);
              break;
            case CVarType::INT16:
              preferences.putShort(targetVar->nvsKey, *(int16_t*)targetVar->ptr);
              break;
            case CVarType::UINT16:
              preferences.putUShort(targetVar->nvsKey, *(uint16_t*)targetVar->ptr);
              break;
            case CVarType::INT32:
              preferences.putInt(targetVar->nvsKey, *(int32_t*)targetVar->ptr);
              break;
            case CVarType::UINT32:
              preferences.putUInt(targetVar->nvsKey, *(uint32_t*)targetVar->ptr);
              break;
            case CVarType::FLOAT:
              preferences.putFloat(targetVar->nvsKey, *(float*)targetVar->ptr);
              break;
            case CVarType::STRING:
              preferences.putString(targetVar->nvsKey, (char*)targetVar->ptr);
              break;
            default:
              break;
            }
            preferences.end();
          }

          if (targetVar->setterCallback) targetVar->setterCallback();
        }
        return false;
      }
      else {
        if (!silent) {
          String value = targetVar->getValueStr();
          SerialPrintf(ConsoleColor::BrightGreen, "%s = %s\n", targetVar->name, value.c_str());
        }
        return true;
      }
    }

    if (!silent) SerialPrintf(ConsoleColor::BrightRed, "Error: '%s' not found\n", targetName.c_str());
    return true;
  }
};

extern Console console;