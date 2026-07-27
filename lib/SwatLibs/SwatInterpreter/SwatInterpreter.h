#pragma once
#include "AST.h"
#include <Arduino.h>
#include <functional>
#include <map>

namespace SwatInterpreter {

class Interpreter {
public:
  Interpreter();
  Value execute(String script, bool silent = false);

  // Variable management
  void  setVariable(String name, Value value);
  Value getVariable(String name);

  // Function registration
  using NativeFunction = std::function<Value(const std::vector<Value>&)>;
  void registerFunction(String name, NativeFunction func);

private:
  std::map<String, Value>          variables;
  std::map<String, NativeFunction> functions;

  Value evaluate(Node* node);
};

// Global instance for easy access
extern Interpreter interpreter;

} // namespace SwatInterpreter