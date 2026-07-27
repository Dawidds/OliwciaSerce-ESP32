#pragma once
#include <Arduino.h>
#include <vector>

namespace SwatInterpreter {

enum TokenType {
  TOK_EOF = 0,

  // Literals
  TOK_NUMBER,     // 123, 4.56
  TOK_STRING,     // "hello"
  TOK_IDENTIFIER, // myVar, print

  // Keywords
  TOK_IF,    // if
  TOK_ELSE,  // else
  TOK_WHILE, // while

  // Operators
  TOK_ASSIGN,    // =
  TOK_PLUS,      // +
  TOK_MINUS,     // -
  TOK_MULTIPLY,  // *
  TOK_DIVIDE,    // /
  TOK_GT,        // >
  TOK_LT,        // <
  TOK_GE,        // >=
  TOK_LE,        // <=
  TOK_EQ,        // ==
  TOK_NEQ,       // !=
  TOK_BANG,      // !
  TOK_INCREMENT, // ++
  TOK_DECREMENT, // --

  // Punctuation
  TOK_LPAREN,    // (
  TOK_RPAREN,    // )
  TOK_LBRACE,    // {
  TOK_RBRACE,    // }
  TOK_SEMICOLON, // ;
  TOK_COMMA      // ,
};

struct Token {
  TokenType type;
  String    text;     // For identifiers and raw text
  float     number;   // For TOK_NUMBER
  int       position; // Character index in original source

  Token(TokenType t, String txt = "", float n = 0, int pos = -1) : type(t), text(txt), number(n), position(pos) {
  }
};

} // namespace SwatInterpreter
