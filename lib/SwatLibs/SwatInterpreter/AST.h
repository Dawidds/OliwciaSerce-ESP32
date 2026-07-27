#pragma once
#include "Token.h"
#include "Value.h"
#include <vector>

namespace SwatInterpreter {

enum NodeType {
  NODE_NUMBER,
  NODE_STRING, // New
  NODE_VARIABLE,
  NODE_BINARY_OP,
  NODE_UNARY_OP,
  NODE_ASSIGN,
  NODE_IF,
  NODE_WHILE,
  NODE_BLOCK,
  NODE_CALL
};

struct Node {
  NodeType type;
  virtual ~Node() {
  }
  Node(NodeType t) : type(t) {
  }
};

struct NumberNode : Node {
  float value;
  NumberNode(float v) : Node(NODE_NUMBER), value(v) {
  }
};

struct StringNode : Node {
  String value;
  StringNode(String v) : Node(NODE_STRING), value(v) {
  }
};

struct VariableNode : Node {
  String name;
  VariableNode(String n) : Node(NODE_VARIABLE), name(n) {
  }
};

struct BinaryOpNode : Node {
  TokenType op;
  Node*     left;
  Node*     right;
  BinaryOpNode(TokenType o, Node* l, Node* r) : Node(NODE_BINARY_OP), op(o), left(l), right(r) {
  }
  ~BinaryOpNode() {
    delete left;
    delete right;
  }
};

struct UnaryOpNode : Node {
  TokenType op;
  Node*     expr;
  UnaryOpNode(TokenType o, Node* e) : Node(NODE_UNARY_OP), op(o), expr(e) {
  }
  ~UnaryOpNode() {
    delete expr;
  }
};

struct AssignNode : Node {
  String name;
  Node*  value;
  AssignNode(String n, Node* v) : Node(NODE_ASSIGN), name(n), value(v) {
  }
  ~AssignNode() {
    delete value;
  }
};

struct BlockNode : Node {
  std::vector<Node*> statements;
  BlockNode() : Node(NODE_BLOCK) {
  }
  ~BlockNode() {
    for (auto s : statements)
      delete s;
  }
};

struct IfNode : Node {
  Node* condition;
  Node* thenBranch;
  Node* elseBranch;
  IfNode(Node* c, Node* t, Node* e) : Node(NODE_IF), condition(c), thenBranch(t), elseBranch(e) {
  }
  ~IfNode() {
    delete condition;
    delete thenBranch;
    if (elseBranch) delete elseBranch;
  }
};

struct WhileNode : Node {
  Node* condition;
  Node* body;
  WhileNode(Node* c, Node* b) : Node(NODE_WHILE), condition(c), body(b) {
  }
  ~WhileNode() {
    delete condition;
    delete body;
  }
};

struct CallNode : Node {
  String             callee;
  std::vector<Node*> args;
  CallNode(String c, std::vector<Node*> a) : Node(NODE_CALL), callee(c), args(a) {
  }
  ~CallNode() {
    for (auto a : args)
      delete a;
  }
};

} // namespace SwatInterpreter
