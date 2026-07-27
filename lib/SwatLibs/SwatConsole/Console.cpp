#include "Console.h"

#include <algorithm>

Console console;

void Console::setupCommandsDefault() {
  // Add bind management commands
  console.addFunctionWithParams(
      "bind",
      [this](const std::vector<String> &args) {
        String key = args[0];
        String command = args[1];

        if (key.length() != 1) {
          SerialPrintf(ConsoleColor::BrightRed, "Error: Key must be a single character\n");
          return;
        }

        console.addBind(key.c_str(), command.c_str(), false);
        console.saveBinds();
        SerialPrintf(ConsoleColor::BrightGreen, "Bound '%s' to: %s\n", key.c_str(),
                     command.c_str());
      },
      {
          {"key", ""},    // Required: single character
          {"command", ""} // Required: command to execute
      },
      "Bind a key to a command");

  console.addFunctionWithParams(
      "unbind",
      [this](const std::vector<String> &args) {
        String key = args[0];

        if (key.length() != 1) {
          SerialPrintf(ConsoleColor::BrightRed, "Error: Key must be a single character\n");
          return;
        }

        // Find and remove binding
        char bindKey = key[0];
        bool found = false;

        for (int i = 0; i < console.binds.size(); i++) {
          if (console.binds[i].key == bindKey) {
            if (console.binds[i].isBuiltIn) {
              SerialPrintf(ConsoleColor::BrightRed, "Error: Cannot unbind built-in key '%c'\n",
                           bindKey);
              return;
            }
            console.binds.erase(console.binds.begin() + i);
            found = true;
            break;
          }
        }

        if (found) {
          console.saveBinds();
          SerialPrintf(ConsoleColor::BrightGreen, "Unbound key '%c'\n", bindKey);
        } else {
          SerialPrintf(ConsoleColor::BrightRed, "Error: Key '%c' not bound\n", bindKey);
        }
      },
      {
          {"key", ""} // Required: single character
      },
      "Unbind a key");

  console.addFunction(
      "binds",
      [this]() {
        if (console.binds.size() == 0) {
          SerialPrintf(ConsoleColor::BrightWhite, "No bindings defined\n");
          return;
        }

        SerialPrintf(ConsoleColor::BrightWhite, "Key bindings:\n");
        for (const auto &bind : console.binds) {
          if (bind.isBuiltIn) {
            SerialPrintf(ConsoleColor::BrightCyan, "  '%c' -> %s (built-in)\n", bind.key,
                         bind.command.c_str());
          } else {
            SerialPrintf(ConsoleColor::BrightGreen, "  '%c' -> %s\n", bind.key,
                         bind.command.c_str());
          }
        }
      },
      "List all key bindings");

  console.addFunctionWithParams(
      "delay",
      [](const std::vector<String> &args) {
        int ms = args[0].toInt();
        SerialPrintf(ConsoleColor::BrightGreen, "Delaying %d ms\n", ms);
        delay(ms);
      },
      {
          {"milliseconds", ""} // Required parameter (empty default)
      },
      "Delay for specified milliseconds");
}

void Console::setupCommandsSort() {
  std::sort(vars.begin(), vars.end(), [](const ConsoleVarDef &a, const ConsoleVarDef &b) {
    bool aIsFunc = (a.type == CVarType::FUNCTION);
    bool bIsFunc = (b.type == CVarType::FUNCTION);

    // If one is variable and other is function, variable comes first
    if (aIsFunc != bIsFunc) {
      return !aIsFunc;
    }

    // Otherwise sort alphabetically by name
    return strcmp(a.name, b.name) < 0;
  });
}
