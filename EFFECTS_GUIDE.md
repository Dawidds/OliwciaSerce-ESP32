# Effect Registration Guide for OliwciaSerce

This guide explains how to create and register a new LED effect in the OliwciaSerce project.

## 1. Create the Effect Class
- Create a new header file in `src/app/fx/` (e.g., `EffectMyNew.h`).
- Inherit from the `Effect` base class.
- Implement required methods: `getName()`, `getDescription()`, `registerParameters()`, and `update()`. 
- Register all effect parameters in `registerParameters()` for console access.

## 2. Add Effect to AppOliwka
- In `AppOliwka.h`:
  - `#include` your new effect header.
  - Add an instance of your effect as a member variable (e.g., `EffectMyNew effectMyNew;`).
- In `AppOliwka.cpp`:
  - In `setupEffects()`, add your effect to the `effects` map:
    ```cpp
    effects["mynew"] = &effectMyNew;
    ```
  - Optionally, set as default or add console key binding.

## 3. Add Console Key Binding
- In `AppOliwka::setupConsole()`, add a line like:
  ```cpp
  console.addBind("M", "play mynew");
  ```
  (where `M` is your chosen key, and `mynew` is the effect name)

## 4. Test
- Build and upload the firmware.
- Use the console or key binding to activate your effect.

---
This file is for AI/chatbot reference. Update as needed for future effect additions.
