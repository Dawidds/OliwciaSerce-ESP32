#pragma once
// SwatConsole2 — CRegistry.h
// Owns a flat array of CSymbol entries. Provides add/find operations.
// No heap allocations — fixed-size array sized by SC_MAX_SYMBOLS.

#include "CSymbol.h"
#include <string.h> // strcmp, strncmp, strlen

class CRegistry {
public:
  // ── Add variable ────────────────────────────────────────────────────────
  // Returns true on success, false if registry is full or name is null.
  bool addVar(const char* name, CVarType type, void* ptr, const char* desc = nullptr, const char* nvsKey = nullptr,
              void (*onChange)(void* ctx) = nullptr, uint8_t extraFlags = 0) {
    if (!name || count_ >= SC_MAX_SYMBOLS) return false;

    CSymbol& s  = symbols_[count_];
    s.name      = name;
    s.desc      = desc;
    s.type      = type;
    s.flags     = extraFlags;
    s.var.ptr   = ptr;
    s.var.nvsKey   = nvsKey;
    s.var.onChange  = onChange;

    if (nvsKey) s.flags |= CS_PERSISTENT;

    count_++;
    return true;
  }

  // ── Add function ────────────────────────────────────────────────────────
  bool addFunc(const char* name, void (*handler)(void* ctx, const char* argv[], uint8_t argc),
               const char* paramStr = nullptr, const char* desc = nullptr, uint8_t extraFlags = 0) {
    if (!name || !handler || count_ >= SC_MAX_SYMBOLS) return false;

    CSymbol& s     = symbols_[count_];
    s.name         = name;
    s.desc         = desc;
    s.type         = CVarType::Func;
    s.flags        = extraFlags;
    s.func.handler  = handler;
    s.func.paramStr = paramStr;

    count_++;
    return true;
  }

  // ── Lookup ──────────────────────────────────────────────────────────────
  // Find by exact name. Returns nullptr if not found.
  CSymbol* findByName(const char* name) {
    if (!name) return nullptr;
    for (uint16_t i = 0; i < count_; i++) {
      if (strcmp(symbols_[i].name, name) == 0) return &symbols_[i];
    }
    return nullptr;
  }

  const CSymbol* findByName(const char* name) const {
    if (!name) return nullptr;
    for (uint16_t i = 0; i < count_; i++) {
      if (strcmp(symbols_[i].name, name) == 0) return &symbols_[i];
    }
    return nullptr;
  }

  // Count symbols whose name starts with the given prefix.
  // If outBuf is not null, fills it with pointers (up to outBufSize).
  uint16_t findByPrefix(const char* prefix, const CSymbol** outBuf = nullptr, uint16_t outBufSize = 0) const {
    if (!prefix) return 0;
    size_t   prefixLen = strlen(prefix);
    uint16_t found     = 0;

    for (uint16_t i = 0; i < count_; i++) {
      if (strncmp(symbols_[i].name, prefix, prefixLen) == 0) {
        if (outBuf && found < outBufSize) {
          outBuf[found] = &symbols_[i];
        }
        found++;
      }
    }
    return found;
  }

  // ── Accessors ───────────────────────────────────────────────────────────
  uint16_t       count() const { return count_; }
  const CSymbol& operator[](uint16_t i) const { return symbols_[i]; }
  CSymbol&       operator[](uint16_t i) { return symbols_[i]; }

private:
  CSymbol  symbols_[SC_MAX_SYMBOLS] = {};
  uint16_t count_                   = 0;
};
