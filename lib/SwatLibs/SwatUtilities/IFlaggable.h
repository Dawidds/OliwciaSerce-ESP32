#pragma once
#include <vector>

enum FlagType { FLAG_NORMAL = 0,
                FLAG_WARNING = 1,
                FLAG_ERROR = 2,
                FLAG_SUCCESS = 3,
                FLAG_FAILURE = 4 };

struct FlagDescriptor {
  uint32_t flag;
  FlagType type;
  const char *name;
};

// Base interface allowing child classes to set flags representing its state.
// Flags can also be marked as warnings or errors which can influence system behavior.
// It expects derived class to define
template <typename Derived>
class IFlaggable {
  public:
  virtual const FlagDescriptor *getPossibleFlags() const {
    return Derived::possibleFlags;
  }

  virtual size_t getPossibleFlagsCount() const {
    return sizeof(Derived::possibleFlags) / sizeof(Derived::possibleFlags[0]);
  }

  inline uint32_t getFlags() const {
    return _flags;
  }

  std::vector<const FlagDescriptor *> getFlagsList() const {
    std::vector<const FlagDescriptor *> list;
    for (uint8_t i = 0; i < 32; i++) {
      uint8_t flag = (1 << i);
      if (_flags & flag) {
        const FlagDescriptor *desc = &getPossibleFlags()[flag];
        list.push_back(desc);
      }
    }
    return list;
  }

  inline bool checkFlag(uint8_t flag) const {
    return (_flags & flag) != 0;
  }

  inline bool checkFlags(uint32_t flags) const {
    return (_flags & flags) == flags;
  }

  inline void setFlags(uint8_t flag, bool state = true) {
    if (state) {
      _flags |= flag;
    } else {
      _flags &= ~flag;
    }
  }

  inline void clearFlags(uint8_t flag) {
    _flags &= ~flag;
  }

  inline void clearAll() {
    _flags = 0;
  }

  inline void clearType(FlagType type) {
    for (uint8_t i = 0; i < 32; i++) {
      uint8_t flag = (1 << i);
      if ((_flags & flag) != 0) {
        const FlagDescriptor *desc = &getPossibleFlags()[i];
        if (desc->type == type) {
          _flags &= ~flag;
        }
      }
    }
  }

  protected:
  uint32_t _flags = 0;
};