#pragma once
#include "AST.h"
#include "Token.h"
#include <vector>

namespace SwatInterpreter {

class Parser {
public:
  Parser(const std::vector<Token>& tokens);
  Node* parse(); // Returns the root node (usually a BlockNode representing the script)

  bool hasError() const {
    return hadError;
  }
  String getErrorMessage() const {
    return errorMessage;
  }
  int getErrorPosition() const {
    return errorPos;
  }

private:
  const std::vector<Token>& tokens;
  int                       current;

  bool   hadError = false;
  String errorMessage;
  int    errorPos = -1;

  Token peek();
  Token previous();
  bool  isAtEnd();
  Token advance();
  bool  check(TokenType type);
  bool  match(TokenType type);
  Token consume(TokenType type, String message);

  // Grammar rules
  Node* statement();
  Node* block();
  Node* ifStatement();
  Node* whileStatement();
  Node* expressionStatement();

  Node* expression();
  Node* assignment();
  Node* equality();
  Node* comparison();
  Node* term();
  Node* factor();
  Node* unary();
  Node* primary();
  Node* call(); // Function calls
};

} // namespace SwatInterpreter
