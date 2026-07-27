#pragma once
#include <Arduino.h>

namespace SwatInterpreter {

enum ValueType { VAL_VOID, VAL_FLOAT, VAL_STRING };

struct Value {
  ValueType type;
  float     number;
  String    text;

  Value() : type(VAL_VOID), number(0) {
  }
  Value(float f) : type(VAL_FLOAT), number(f) {
  }
  Value(String s) : type(VAL_STRING), number(0), text(s) {
  }
  Value(const char* s) : type(VAL_STRING), number(0), text(s) {
  }
  Value(int i) : type(VAL_FLOAT), number((float)i) {
  }

  // String representation for printing
  String toString() const {
    if (type == VAL_STRING) return text;
    if (type == VAL_FLOAT) {
      // Remove trailing zeros for cleaner output
      String s = String(number);
      if (s.endsWith(".00"))
        s = s.substring(0, s.length() - 3);
      else if (s.indexOf('.') > 0) {
        while (s.endsWith("0"))
          s = s.substring(0, s.length() - 1);
        if (s.endsWith(".")) s = s.substring(0, s.length() - 1);
      }
      return s;
    }
    return "";
  }

  // Auto-convert to float for math
  float toFloat() const {
    if (type == VAL_FLOAT) return number;
    if (type == VAL_STRING) return text.toFloat();
    return 0.0f;
  }

  // Checking truthiness (for if/while)
  bool isTrue() const {
    if (type == VAL_FLOAT) return number != 0;
    if (type == VAL_STRING) return text.length() > 0; // consistent with other languages
    return false;
  }

  bool isNumber() const {
    return type == VAL_FLOAT;
  }

  bool isString() const {
    return type == VAL_STRING;
  }
};

} // namespace SwatInterpreter
