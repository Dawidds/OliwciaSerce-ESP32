#pragma once
// SwatConsole2 — CSymbol.h
// Defines the core data structure for a single registered console symbol
// (variable or function).

#include <stdint.h>

// ── Configuration defaults (override via build_flags or before #include) ──
#ifndef SC_MAX_SYMBOLS
#define SC_MAX_SYMBOLS 48
#endif

#ifndef SC_INPUT_MAX_LEN
#define SC_INPUT_MAX_LEN 128
#endif

// ── Type tag ──────────────────────────────────────────────────────────────
enum class CVarType : uint8_t {
  Bool,
  I8,
  U8,
  I16,
  U16,
  I32,
  U32,
  Float,
  Str,
  Func,
};

// ── Flags bitmask ─────────────────────────────────────────────────────────
static constexpr uint8_t CS_PERSISTENT = 1 << 0; // save/load in NVS profile
static constexpr uint8_t CS_HAS_RANGE  = 1 << 1; // iRange/fRange is valid
static constexpr uint8_t CS_READ_ONLY  = 1 << 2; // display only, cannot set
static constexpr uint8_t CS_EXPERT     = 1 << 3; // hidden unless expert mode
// reserved: bits 4-7

// ── The symbol ────────────────────────────────────────────────────────────
struct CSymbol {
  const char* name; // flash string literal, e.g. "plot.pos.x"
  const char* desc; // flash string literal, nullptr = no description
  CVarType    type;
  uint8_t     flags;

  union {
    // ── Variable data (type != Func) ────────────────────────────────────
    struct {
      void*       ptr;    // pointer to the actual C++ variable
      const char* nvsKey; // flash literal ≤15 chars, nullptr = not persistent

      void (*onChange)(void* ctx); // optional, called after value is written

      union {
        struct {
          int32_t min, max;
        } iRange;
        struct {
          float min, max;
        } fRange;
      };
    } var;

    // ── Function data (type == Func) ────────────────────────────────────
    struct {
      void (*handler)(void* ctx, const char* argv[], uint8_t argc);
      const char* paramStr; // "speed,ramp=10" or nullptr — parsed lazily
    } func;
  };
};
