#include "SwatInterpreter.h"
#include "Lexer.h"
#include "Parser.h"
#include <SerialHelper.h>

namespace SwatInterpreter {

Interpreter interpreter;

static void printParseError(const String& script, const String& msg, int pos) {
  SerialPrintf({ConsoleColor::BrightRed, ConsoleColor::Bold}, "Error: %s at pos %d\n", msg.c_str(), pos);
  SerialPrint(script.c_str());
  SerialPrint("\n");
  if (pos >= 0) {
    String caret;
    for (int i = 0; i < pos; i++)
      caret += ' ';
    caret += '^';
    SerialPrint(caret.c_str());
    SerialPrint("\n");
  }
}


Interpreter::Interpreter() {
  // Register default functions
  registerFunction("min", [](const std::vector<Value>& args) {
    if (args.size() < 2) return Value(0.0f);
    if (args[0].type != VAL_FLOAT || args[1].type != VAL_FLOAT) return Value(0.0f);
    return Value(min(args[0].toFloat(), args[1].toFloat()));
  });

  registerFunction("max", [](const std::vector<Value>& args) {
    if (args.size() < 2) return Value(0.0f);
    if (args[0].type != VAL_FLOAT || args[1].type != VAL_FLOAT) return Value(0.0f);
    return Value(max(args[0].toFloat(), args[1].toFloat()));
  });

  registerFunction("print", [](const std::vector<Value>& args) {
    for (const auto& v : args) {
      Serial.print(v.toString());
      Serial.print(" ");
    }
    Serial.println();
    return Value(); // Void/Null return
  });
}

Value Interpreter::execute(String script, bool silent) {
  Lexer              lexer(script);
  std::vector<Token> tokens = lexer.tokenize();

  Parser parser(tokens);
  Node*  root = parser.parse();

  Value result;
  if (root) {
    result = evaluate(root);
    delete root;
  }
  else if (parser.hasError() && !silent) {
    printParseError(script, parser.getErrorMessage(), parser.getErrorPosition());
  }
  return result;
}

void Interpreter::setVariable(String name, Value value) {
  variables[name] = value;
}

Value Interpreter::getVariable(String name) {
  if (variables.count(name)) {
    return variables[name];
  }
  return Value(0.0f); // Default to 0
}

void Interpreter::registerFunction(String name, NativeFunction func) {
  functions[name] = func;
}

Value Interpreter::evaluate(Node* node) {
  if (!node) return Value();

  switch (node->type) {
  case NODE_NUMBER:
    return Value(static_cast<NumberNode*>(node)->value);

  case NODE_STRING:
    return Value(static_cast<StringNode*>(node)->value);

  case NODE_UNARY_OP: {
    UnaryOpNode* u = (UnaryOpNode*)node;
    Value        v = evaluate(u->expr);

    switch (u->op) {
    case TOK_MINUS:
      return Value(-v.toFloat());
    case TOK_PLUS:
      return Value(v.toFloat());
    case TOK_BANG:
      return Value(v.isTrue() ? 0.0f : 1.0f);
    case TOK_INCREMENT:
    case TOK_DECREMENT: {
      if (u->expr->type == NODE_VARIABLE) {
        String name = ((VariableNode*)u->expr)->name;
        Value  cur  = getVariable(name);
        float  f    = cur.toFloat();
        if (u->op == TOK_INCREMENT)
          f += 1.0f;
        else
          f -= 1.0f;
        Value updated(f);
        setVariable(name, updated);
        return updated;
      }
      return Value();
    }
    default:
      return Value();
    }
  }

  case NODE_VARIABLE: {
    String name = static_cast<VariableNode*>(node)->name;
    return getVariable(name);
  }

  case NODE_BINARY_OP: {
    BinaryOpNode* b = static_cast<BinaryOpNode*>(node);
    Value         l = evaluate(b->left);
    Value         r = evaluate(b->right);

    // String Concatenation if either is a string
    if (b->op == TOK_PLUS && (l.isString() || r.isString())) {
      return Value(l.toString() + r.toString());
    }

    // Math / comparison operations use numeric auto-cast
    float lf = l.toFloat();
    float rf = r.toFloat();

    switch (b->op) {
    case TOK_PLUS:
      return Value(lf + rf);
    case TOK_MINUS:
      return Value(lf - rf);
    case TOK_MULTIPLY:
      return Value(lf * rf);
    case TOK_DIVIDE:
      return Value((rf != 0) ? lf / rf : 0.0f);
    case TOK_GT:
      return Value((lf > rf) ? 1.0f : 0.0f);
    case TOK_LT:
      return Value((lf < rf) ? 1.0f : 0.0f);
    case TOK_GE:
      return Value((lf >= rf) ? 1.0f : 0.0f);
    case TOK_LE:
      return Value((lf <= rf) ? 1.0f : 0.0f);
    case TOK_EQ:
      if (l.isString() && r.isString()) return Value((l.text == r.text) ? 1.0f : 0.0f);
      return Value((lf == rf) ? 1.0f : 0.0f);
    case TOK_NEQ:
      if (l.isString() && r.isString()) return Value((l.text != r.text) ? 1.0f : 0.0f);
      return Value((lf != rf) ? 1.0f : 0.0f);
    default:
      return Value();
    }
  }

  case NODE_ASSIGN: {
    AssignNode* a   = static_cast<AssignNode*>(node);
    Value       val = evaluate(a->value);
    setVariable(a->name, val);
    return val;
  }

  case NODE_IF: {
    IfNode* i    = static_cast<IfNode*>(node);
    Value   cond = evaluate(i->condition);
    if (cond.isTrue()) {
      return evaluate(i->thenBranch);
    }
    else if (i->elseBranch) {
      return evaluate(i->elseBranch);
    }
    return Value();
  }

  case NODE_WHILE: {
    WhileNode* w      = static_cast<WhileNode*>(node);
    Value      result = Value(0.0f);
    int        safety = 0;
    while (evaluate(w->condition).isTrue()) {
      result = evaluate(w->body);
      if (++safety > 10000) break;
    }
    return result;
  }

  case NODE_BLOCK: {
    BlockNode* blk        = static_cast<BlockNode*>(node);
    Value      lastResult = Value(0.0f);
    for (Node* stmt : blk->statements) {
      lastResult = evaluate(stmt);
    }
    return lastResult;
  }

  case NODE_CALL: {
    CallNode* c = static_cast<CallNode*>(node);
    if (functions.count(c->callee)) {
      std::vector<Value> args;
      for (Node* argNode : c->args) {
        args.push_back(evaluate(argNode));
      }
      return functions[c->callee](args);
    }
    return Value();
  }
  }
  return Value();
}

} // namespace SwatInterpreter
