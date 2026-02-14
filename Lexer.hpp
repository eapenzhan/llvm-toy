#pragma once
//===----------------------------------------------------------------------===//
// Kaleidoscope Lexer
//
// 覆盖教程全部章节的语言特性：
//   - 数字字面量、标识符、注释        (Ch.1)
//   - def / extern                     (Ch.2)
//   - if/then/else                     (Ch.5)
//   - for/in                           (Ch.5)
//   - unary / binary 自定义运算符     (Ch.6)
//   - var/in (可变变量)               (Ch.7)
//===----------------------------------------------------------------------===//

#include <string>
#include <cstdio>

//===----------------------------------------------------------------------===//
// Token 枚举
// 负数枚举值给"特殊 token"，正数 / ASCII 值给单字符运算符
//===----------------------------------------------------------------------===//
enum Token {
  // 文件结束
  tok_eof = -1,

  // 关键字
  tok_def    = -2,
  tok_extern = -3,

  // 基本字面量
  tok_identifier = -4,
  tok_number     = -5,

  // 控制流 (Ch.5)
  tok_if   = -6,
  tok_then = -7,
  tok_else = -8,
  tok_for  = -9,
  tok_in   = -10,

  // 自定义运算符 (Ch.6)
  tok_binary = -11,
  tok_unary  = -12,

  // 可变变量 (Ch.7)
  tok_var = -13,
};

//===----------------------------------------------------------------------===//
// Lexer 全局状态（与教程保持一致的简单实现风格）
//===----------------------------------------------------------------------===//
inline std::string IdentifierStr; ///< tok_identifier 时填充
inline double      NumVal;        ///< tok_number 时填充

/// gettok - 从 stdin 读取下一个 token 并返回其 Token 枚举值
/// 对于单字符运算符，直接返回该字符的 ASCII 值
inline int gettok() {
  static int LastChar = ' ';

  // 跳过空白字符
  while (isspace(LastChar))
    LastChar = getchar();

  //-------------------------------------------------------------------------
  // 标识符 & 关键字：[a-zA-Z][a-zA-Z0-9]*
  //-------------------------------------------------------------------------
  if (isalpha(LastChar)) {
    IdentifierStr = static_cast<char>(LastChar);
    while (isalnum((LastChar = getchar())))
      IdentifierStr += static_cast<char>(LastChar);

    if (IdentifierStr == "def")    return tok_def;
    if (IdentifierStr == "extern") return tok_extern;
    if (IdentifierStr == "if")     return tok_if;
    if (IdentifierStr == "then")   return tok_then;
    if (IdentifierStr == "else")   return tok_else;
    if (IdentifierStr == "for")    return tok_for;
    if (IdentifierStr == "in")     return tok_in;
    if (IdentifierStr == "binary") return tok_binary;
    if (IdentifierStr == "unary")  return tok_unary;
    if (IdentifierStr == "var")    return tok_var;
    return tok_identifier;
  }

  //-------------------------------------------------------------------------
  // 数字字面量：[0-9.]+ （Kaleidoscope 只有 double 类型）
  //-------------------------------------------------------------------------
  if (isdigit(LastChar) || LastChar == '.') {
    std::string NumStr;
    do {
      NumStr += static_cast<char>(LastChar);
      LastChar = getchar();
    } while (isdigit(LastChar) || LastChar == '.');

    NumVal = strtod(NumStr.c_str(), nullptr);
    return tok_number;
  }

  //-------------------------------------------------------------------------
  // 注释：# 直到行末
  //-------------------------------------------------------------------------
  if (LastChar == '#') {
    do {
      LastChar = getchar();
    } while (LastChar != EOF && LastChar != '\n' && LastChar != '\r');

    if (LastChar != EOF)
      return gettok(); // 递归读取注释后的下一个 token
  }

  //-------------------------------------------------------------------------
  // 文件结束
  //-------------------------------------------------------------------------
  if (LastChar == EOF)
    return tok_eof;

  //-------------------------------------------------------------------------
  // 其他单字符运算符（'+', '-', '*', '<', '(', ')' 等）
  // 直接返回 ASCII 值，由 Parser 处理
  //-------------------------------------------------------------------------
  int ThisChar = LastChar;
  LastChar = getchar();
  return ThisChar;
}