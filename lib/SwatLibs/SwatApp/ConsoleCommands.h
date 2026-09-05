#include "AppDependencies.h"
#include <App.h>
#include <Config_App.h>
#include <Helpers.h>
#include <Console.h>

#ifdef CFG_APP_ENABLE_CONSOLE

namespace AppConsoleCommands {
void registerCommandsBasic(App* app, Console* console);
void registerCommandsTaskMgr(App* app, Console* console);
void registerCommandsProfiles(App* app, Console* console);

void registerCommands(App* app, Console* console) {
  if (CFG_APP_CONSOLE_ADDCOMMANDS_BASIC) {
    registerCommandsBasic(app, console);
  }
  if (CFG_APP_CONSOLE_ADDCOMMANDS_TASKMGR) {
    registerCommandsTaskMgr(app, console);
  }
  if (CFG_APP_CONSOLE_ADDCOMMANDS_PROFILES) {
    registerCommandsProfiles(app, console);
  }
}

void registerCommandsBasic(App* app, Console* console) {
  console->setupCommandsDefault();

  console->addFunction(
    "restart",
    [app]() {
      app->restart();
    },
    "Restart ESP32");
  console->addFunction("nvs.dump", nvs_dump, "Print entire NVS contents");
  console->addFunction("nvs.stats", nvs_stats, "Show NVS usage statistics");
  console->addFunctionWithParams(
    "nvs.namespace.delete",
    [](const std::vector<String>& args) {
      String namespaceName = args[0];
      if (namespaceName.length() == 0) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Namespace name required\n");
        return;
      }
      nvs_clear_ns(namespaceName.c_str());
    },
    {{"name", ""}}, "Delete all entries in a namespace");
  console->addFunction(
    "sys.partitions",
    []() {
      SerialPrintf("Partition Table:\n");
      esp_partition_iterator_t it = esp_partition_find(ESP_PARTITION_TYPE_ANY, ESP_PARTITION_SUBTYPE_ANY, NULL);
      while (it != NULL) {
        const esp_partition_t* part = esp_partition_get(it);
        SerialPrintf("  %-12s type=%d subtype=%d addr=0x%06X size=0x%06X\n", part->label, part->type, part->subtype,
                     part->address, part->size);
        it = esp_partition_next(it);
      }
      esp_partition_iterator_release(it);
    },
    "Show partition table");
}

void registerCommandsTaskMgr(App* app, Console* console) {
  console->addFunctionWithParams(
    "tasks",
    [app](const std::vector<String>& args) {
      taskMgr.PrintStatsNew();
    },
    {}, "Display tasks and stats");
}

void registerCommandsProfiles(App* app, Console* console) {
  console->addFunctionWithParams(
    "app.cfg.saveAs",
    [app, console](const std::vector<String>& args) {
      String profile = args[0];
      if (profile.length() == 0) {
        app->logError("Profile name required");
        return;
      }
      // Use App method to ensure global config is updated
      app->configProfileSaveAs(profile.c_str(), true);
    },
    {{"profile", ""}}, "Save current configuration to a new profile");

  console->addFunctionWithParams(
    "app.cfg.create",
    [app, console](const std::vector<String>& args) {
      ::String profile = args[0].c_str();
      if (profile.length() == 0) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Profile name required\n");
        return;
      }

      // 1. Create/Clear namespace
      ::String ns = ::String(CFG_APP_CONFIG_PROFILE_PREFIX) + profile;
      if (ns.length() > 15) ns = ns.substring(0, 15);

      Preferences p;
      if (!p.begin(ns.c_str(), false)) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Failed to open NVS namespace '%s'\n", ns.c_str());
        return;
      }
      p.clear();                                         // Make sure it's empty
      size_t written = p.putULong("_created", millis()); // Add marker so namespace exists
      if (written == 0) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Failed to write to NVS namespace '%s'\n", ns.c_str());
      }
      p.end();

      // 2. Set as active
      Preferences global;
      global.begin(CFG_APP_CONFIG_NS, false);
      global.putString("profile", profile);
      global.end();

      // 3. Reboot
      SerialPrintf({ConsoleColor::BrightGreen}, "Profile '%s' created. Rebooting...\n", profile.c_str());
      delay(500);
      ESP.restart();
    },
    {{"profile", ""}}, "Create empty profile and reboots to restore factory settings");

  console->addFunctionWithParams(
    "app.cfg.delete",
    [app, console](const std::vector<String>& args) {
      ::String profile = args[0].c_str();
      if (profile.length() == 0) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Profile name required\n");
        return;
      }

      if (profile == CFG_APP_CONFIG_PROFILE_DEFAULT) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Cannot delete default profile\n");
        return;
      }

      if (!console->hasProfile(profile)) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Profile '%s' not found\n", profile.c_str());
        return;
      }

      ::String ns = ::String(CFG_APP_CONFIG_PROFILE_PREFIX) + profile;
      if (ns.length() > 15) ns = ns.substring(0, 15);

      Preferences p;
      p.begin(ns.c_str(), false);
      p.clear();
      p.end();

      SerialPrintf({ConsoleColor::BrightGreen}, "Profile '%s' deleted.\n", profile.c_str());

      if (console->currentProfile == profile) {
        SerialPrintf("Switching to default profile...\n");
        console->configLoad(CFG_APP_CONFIG_PROFILE_DEFAULT);
      }
    },
    {{"profile", ""}}, "Delete a configuration profile");

  console->addFunction(
    "app.cfg.list",
    [app, console]() {
      SerialPrintf("Available profiles:\n");

      nvs_iterator_t it  = NULL;
      esp_err_t      res = nvs_entry_find("nvs", NULL, NVS_TYPE_ANY, &it);
      if (res != ESP_OK || it == NULL) {
        SerialPrintf("  (none found)\n");
        // Even if none found in NVS, default is always implicit
        if (console->currentProfile == CFG_APP_CONFIG_PROFILE_DEFAULT)
          SerialPrintf(" * %s (active)\n", CFG_APP_CONFIG_PROFILE_DEFAULT);
        else
          SerialPrintf(" - %s\n", CFG_APP_CONFIG_PROFILE_DEFAULT);
        return;
      }

      std::vector<String> profiles;
      while (it != NULL) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);

        if (strncmp(info.namespace_name, CFG_APP_CONFIG_PROFILE_PREFIX, 3) == 0) {
          String pName = String(info.namespace_name).substring(3);
          bool   found = false;
          for (const auto& s : profiles)
            if (s == pName) found = true;
          if (!found) profiles.push_back(pName);
        }
        if (nvs_entry_next(&it) != ESP_OK) break;
      }
      if (it != NULL) nvs_release_iterator(it);

      // Always show default if not found
      bool defaultFound = false;
      for (const auto& p : profiles)
        if (p == CFG_APP_CONFIG_PROFILE_DEFAULT) defaultFound = true;
      if (!defaultFound) profiles.push_back(CFG_APP_CONFIG_PROFILE_DEFAULT);

      for (const auto& p : profiles) {
        if (p == console->currentProfile) {
          SerialPrintf(" * %s (active)\n", p.c_str());
        }
        else {
          SerialPrintf(" - %s\n", p.c_str());
        }
      }
    },
    "List available configuration profiles");

  console->addFunctionWithParams(
    "app.cfg.load",
    [app, console](const std::vector<String>& args) {
      String profile = args[0];
      if (profile.length() == 0) {
        SerialPrintf(ConsoleColor::BrightRed, "Error: Profile name required\n");
        return;
      }
      app->configProfileLoad(profile.c_str(), true);
    },
    {{"profile", ""}}, "Load configuration from a profile");
}
} // namespace AppConsoleCommands

#endif