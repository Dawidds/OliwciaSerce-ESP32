#pragma once
#include "Token.h"

namespace SwatInterpreter {

class Lexer {
public:
  Lexer(const String& source);
  std::vector<Token> tokenize();

private:
  String src;
  int    pos;
  int    len;
  char   current();
  void   advance();
  bool   isAtEnd();

  Token number();
  Token string();
  Token identifier();
};

} // namespace SwatInterpreter
