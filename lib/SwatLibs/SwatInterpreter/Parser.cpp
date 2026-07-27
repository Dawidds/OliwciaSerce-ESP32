#include "Parser.h"

namespace SwatInterpreter {

Parser::Parser(const std::vector<Token>& t) : tokens(t), current(0) {
}

Node* Parser::parse() {
  BlockNode* root = new BlockNode();
  while (!isAtEnd() && !hadError) {
    Node* stmt = statement();
    if (stmt) root->statements.push_back(stmt);
  }
  if (hadError) {
    delete root;
    return nullptr;
  }
  return root;
}

// --- Helpers ---

Token Parser::peek() {
  return tokens[current];
}

Token Parser::previous() {
  return tokens[current - 1];
}

bool Parser::isAtEnd() {
  return peek().type == TOK_EOF;
}

Token Parser::advance() {
  if (!isAtEnd()) current++;
  return previous();
}

bool Parser::check(TokenType type) {
  if (isAtEnd()) return false;
  return peek().type == type;
}

bool Parser::match(TokenType type) {
  if (check(type)) {
    advance();
    return true;
  }
  return false;
}

Token Parser::consume(TokenType type, String message) {
  if (check(type)) return advance();

  if (!hadError) {
    hadError     = true;
    errorMessage = message;
    errorPos     = peek().position;
  }

  return peek();
}

// --- Grammar ---

Node* Parser::statement() {
  if (match(TOK_IF)) return ifStatement();
  if (match(TOK_WHILE)) return whileStatement();
  if (match(TOK_LBRACE)) return block();
  return expressionStatement();
}

Node* Parser::block() {
  BlockNode* node = new BlockNode();
  while (!check(TOK_RBRACE) && !isAtEnd()) {
    node->statements.push_back(statement());
  }
  consume(TOK_RBRACE, "Expect '}' after block.");
  return node;
}

Node* Parser::ifStatement() {
  consume(TOK_LPAREN, "Expect '(' after 'if'.");
  Node* condition = expression();
  consume(TOK_RPAREN, "Expect ')' after if condition.");

  Node* thenBranch = statement();
  Node* elseBranch = nullptr;

  if (match(TOK_ELSE)) {
    elseBranch = statement();
  }

  return new IfNode(condition, thenBranch, elseBranch);
}

Node* Parser::whileStatement() {
  consume(TOK_LPAREN, "Expect '(' after 'while'.");
  Node* condition = expression();
  consume(TOK_RPAREN, "Expect ')' after while condition.");
  Node* body = statement();
  return new WhileNode(condition, body);
}

Node* Parser::expressionStatement() {
  Node* expr = expression();
  // Optional semicolon
  match(TOK_SEMICOLON);
  return expr;
}

Node* Parser::expression() {
  return assignment();
}

Node* Parser::assignment() {
  Node* expr = equality();

  if (match(TOK_ASSIGN)) {
    // The left side (expr) must be a variable
    if (expr->type == NODE_VARIABLE) {
      String name = static_cast<VariableNode*>(expr)->name;
      delete expr; // We don't need the variable node, we convert it to assignment
      Node* value = assignment();
      return new AssignNode(name, value);
    }
    // Error: Invalid assignment target
  }

  return expr;
}

Node* Parser::equality() {
  Node* expr = comparison();
  while (match(TOK_EQ) || match(TOK_NEQ)) {
    TokenType op    = previous().type;
    Node*     right = comparison();
    expr            = new BinaryOpNode(op, expr, right);
  }
  return expr;
}

Node* Parser::comparison() {
  Node* expr = term();
  while (match(TOK_GT) || match(TOK_LT) || match(TOK_GE) || match(TOK_LE)) {
    TokenType op    = previous().type;
    Node*     right = term();
    expr            = new BinaryOpNode(op, expr, right);
  }
  return expr;
}

Node* Parser::term() {
  Node* expr = factor();
  while (match(TOK_PLUS) || match(TOK_MINUS)) {
    TokenType op    = previous().type;
    Node*     right = factor();
    expr            = new BinaryOpNode(op, expr, right);
  }
  return expr;
}

Node* Parser::factor() {
  Node* expr = unary();
  while (match(TOK_MULTIPLY) || match(TOK_DIVIDE)) {
    TokenType op    = previous().type;
    Node*     right = unary();
    expr            = new BinaryOpNode(op, expr, right);
  }
  return expr;
}

Node* Parser::unary() {
  if (match(TOK_MINUS) || match(TOK_PLUS) || match(TOK_BANG) || match(TOK_INCREMENT) || match(TOK_DECREMENT)) {
    TokenType op   = previous().type;
    Node*     expr = unary();

    if (!expr) return nullptr;

    if ((op == TOK_INCREMENT || op == TOK_DECREMENT) && expr->type != NODE_VARIABLE) {
      if (!hadError) {
        hadError     = true;
        errorMessage = "Invalid target for ++/-- (must be variable)";
        errorPos     = previous().position;
      }
      delete expr;
      return nullptr;
    }

    return new UnaryOpNode(op, expr);
  }

  return primary();
}

Node* Parser::primary() {
  if (match(TOK_NUMBER)) {
    return new NumberNode(previous().number);
  }

  if (match(TOK_STRING)) {
    return new StringNode(previous().text);
  }

  if (match(TOK_IDENTIFIER)) {
    String name = previous().text;
    // Check for function call
    if (match(TOK_LPAREN)) {
      std::vector<Node*> args;
      if (!check(TOK_RPAREN)) {
        do {
          args.push_back(expression());
        } while (match(TOK_COMMA));
      }
      consume(TOK_RPAREN, "Expect ')' after arguments.");
      return new CallNode(name, args);
    }
    return new VariableNode(name);
  }

  if (match(TOK_LPAREN)) {
    Node* expr = expression();
    consume(TOK_RPAREN, "Expect ')' after expression.");
    return expr;
  }

  // Error or empty
  return nullptr;
}

} // namespace SwatInterpreter
