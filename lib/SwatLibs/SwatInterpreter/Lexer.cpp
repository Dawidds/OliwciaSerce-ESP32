#include "Lexer.h"

namespace SwatInterpreter {

Lexer::Lexer(const String& source) : src(source), pos(0) {
  len = src.length();
}

char Lexer::current() {
  if (pos >= len) return '\0';
  return src[pos];
}

void Lexer::advance() {
  pos++;
}

bool Lexer::isAtEnd() {
  return pos >= len;
}

std::vector<Token> Lexer::tokenize() {
  std::vector<Token> tokens;

  while (!isAtEnd()) {
    char c = current();

    // Skip whitespace
    if (isSpace(c)) {
      advance();
      continue;
    }

    // Numbers
    if (isdigit(c)) {
      tokens.push_back(number());
      continue;
    }

    // Strings
    if (c == '"' || c == '\'') {
      tokens.push_back(string());
      continue;
    }

    // Identifiers and Keywords
    if (isalpha(c) || c == '_') {
      tokens.push_back(identifier());
      continue;
    }

    // Single or multi-char tokens
    switch (c) {
    case '(': {
      int start = pos;
      tokens.push_back(Token(TOK_LPAREN, "", 0, start));
      advance();
      break;
    }
    case ')': {
      int start = pos;
      tokens.push_back(Token(TOK_RPAREN, "", 0, start));
      advance();
      break;
    }
    case '{': {
      int start = pos;
      tokens.push_back(Token(TOK_LBRACE, "", 0, start));
      advance();
      break;
    }
    case '}': {
      int start = pos;
      tokens.push_back(Token(TOK_RBRACE, "", 0, start));
      advance();
      break;
    }
    case ';': {
      int start = pos;
      tokens.push_back(Token(TOK_SEMICOLON, "", 0, start));
      advance();
      break;
    }
    case ',': {
      int start = pos;
      tokens.push_back(Token(TOK_COMMA, "", 0, start));
      advance();
      break;
    }
    case '+': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '+') {
        tokens.push_back(Token(TOK_INCREMENT, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_PLUS, "", 0, start));
      }
      break;
    }
    case '-': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '-') {
        tokens.push_back(Token(TOK_DECREMENT, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_MINUS, "", 0, start));
      }
      break;
    }
    case '*': {
      int start = pos;
      tokens.push_back(Token(TOK_MULTIPLY, "", 0, start));
      advance();
      break;
    }
    case '/': {
      int start = pos;
      tokens.push_back(Token(TOK_DIVIDE, "", 0, start));
      advance();
      break;
    }

    case '=': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '=') {
        tokens.push_back(Token(TOK_EQ, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_ASSIGN, "", 0, start));
      }
      break;
    }

    case '>': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '=') {
        tokens.push_back(Token(TOK_GE, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_GT, "", 0, start));
      }
      break;
    }

    case '<': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '=') {
        tokens.push_back(Token(TOK_LE, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_LT, "", 0, start));
      }
      break;
    }

    case '!': {
      int start = pos;
      advance();
      if (!isAtEnd() && current() == '=') {
        tokens.push_back(Token(TOK_NEQ, "", 0, start));
        advance();
      }
      else {
        tokens.push_back(Token(TOK_BANG, "", 0, start));
      }
      break;
    }

    default:
      // Unknown char, just skip
      advance();
      break;
    }
  }

  tokens.push_back(Token(TOK_EOF, "", 0, pos));
  return tokens;
}

Token Lexer::number() {
  String numStr = "";
  bool   hasDot = false;
  int    start  = pos;

  while (!isAtEnd()) {
    char c = current();
    if (isdigit(c)) {
      numStr += c;
      advance();
    }
    else if (c == '.' && !hasDot) {
      numStr += c;
      hasDot = true;
      advance();
    }
    else {
      break;
    }
  }
  return Token(TOK_NUMBER, "", numStr.toFloat(), start);
}

Token Lexer::string() {
  char quote = current();
  int  start = pos;
  advance(); // Skip opening quote
  String str = "";
  while (!isAtEnd() && current() != quote) {
    str += current();
    advance();
  }
  if (!isAtEnd()) {
    advance(); // Skip closing quote
  }
  return Token(TOK_STRING, str, 0, start);
}

Token Lexer::identifier() {
  String idStr = "";
  int    start = pos;
  while (!isAtEnd() && (isalnum(current()) || current() == '_')) {
    idStr += current();
    advance();
  }

  if (idStr == "if") return Token(TOK_IF, idStr, 0, start);
  if (idStr == "else") return Token(TOK_ELSE, idStr, 0, start);
  if (idStr == "while") return Token(TOK_WHILE, idStr, 0, start);

  return Token(TOK_IDENTIFIER, idStr, 0, start);
}

} // namespace SwatInterpreter
