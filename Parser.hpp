#pragma once
//===----------------------------------------------------------------------===//
// Kaleidoscope Parser
//
// 使用两种技术：
//   1. 递归下降解析（Recursive Descent）：用于顶层定义、if、for、var 等
//   2. 运算符优先级解析（Operator-Precedence Parsing）：用于二元表达式
//
// 入口函数：
//   ParseTopLevelExpr()  - 解析一个顶层表达式（包裹成匿名函数）
//   ParseDefinition()    - 解析 def 函数定义
//   ParseExtern()        - 解析 extern 声明
//===----------------------------------------------------------------------===//

#include "Lexer.hpp"
#include "AST.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cassert>

//===----------------------------------------------------------------------===//
// Parser 辅助：Token 缓冲区
//===----------------------------------------------------------------------===//

/// CurTok - 当前正在查看的 token
inline int CurTok;

/// getNextToken - 读取下一个 token，写入 CurTok 并返回
inline int getNextToken() {
  return CurTok = gettok();
}

//===----------------------------------------------------------------------===//
// 错误处理辅助
//===----------------------------------------------------------------------===//

/// LogError - 打印错误信息，返回 nullptr（用于 ExprAST*）
inline ExprASTPtr LogError(const char *Str) {
  fprintf(stderr, "Error: %s\n", Str);
  return nullptr;
}

/// LogErrorP - 打印错误信息，返回 nullptr（用于 PrototypeAST*）
inline std::unique_ptr<PrototypeAST> LogErrorP(const char *Str) {
  LogError(Str);
  return nullptr;
}

//===----------------------------------------------------------------------===//
// 运算符优先级表
// 内置运算符：< + - *
// Ch.6 允许用户动态注册自定义二元运算符
//===----------------------------------------------------------------------===//
inline std::map<char, int> BinopPrecedence = {
  {'=', 2},   // Ch.7 赋值运算符（最低优先级）
  {'<', 10},
  {'+', 20},
  {'-', 20},
  {'*', 40},  // 最高内置优先级
};

/// GetTokPrecedence - 返回当前 token（作为二元运算符）的优先级
/// 若不是合法的二元运算符则返回 -1
inline int GetTokPrecedence() {
  if (!isascii(CurTok))
    return -1;
  auto it = BinopPrecedence.find(static_cast<char>(CurTok));
  if (it == BinopPrecedence.end())
    return -1;
  return it->second;
}

//===----------------------------------------------------------------------===//
// 前向声明（各 Parse 函数相互递归）
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseExpression();
static ExprASTPtr ParseBinOpRHS(int ExprPrec, ExprASTPtr LHS);
static ExprASTPtr ParsePrimary();
static ExprASTPtr ParseUnary();

//===----------------------------------------------------------------------===//
// 基本表达式解析
//===----------------------------------------------------------------------===//

/// ParseNumberExpr - 解析数字字面量
/// numberexpr ::= number
static ExprASTPtr ParseNumberExpr() {
  auto Result = std::make_unique<NumberExprAST>(NumVal);
  getNextToken(); // 消耗数字 token
  return Result;
}

/// ParseParenExpr - 解析括号表达式
/// parenexpr ::= '(' expression ')'
static ExprASTPtr ParseParenExpr() {
  getNextToken(); // 消耗 '('
  auto V = ParseExpression();
  if (!V)
    return nullptr;
  if (CurTok != ')')
    return LogError("expected ')'");
  getNextToken(); // 消耗 ')'
  return V;
}

/// ParseIdentifierExpr - 解析标识符或函数调用
/// identifierexpr
///   ::= identifier                      (变量引用)
///   ::= identifier '(' expression* ')'  (函数调用)
static ExprASTPtr ParseIdentifierExpr() {
  std::string IdName = IdentifierStr;
  getNextToken(); // 消耗标识符

  // 不是函数调用 → 变量引用
  if (CurTok != '(')
    return std::make_unique<VariableExprAST>(IdName);

  // 函数调用
  getNextToken(); // 消耗 '('
  std::vector<ExprASTPtr> Args;

  if (CurTok != ')') {
    while (true) {
      if (auto Arg = ParseExpression())
        Args.push_back(std::move(Arg));
      else
        return nullptr;

      if (CurTok == ')')
        break;

      if (CurTok != ',')
        return LogError("expected ')' or ',' in argument list");
      getNextToken(); // 消耗 ','
    }
  }
  getNextToken(); // 消耗 ')'
  return std::make_unique<CallExprAST>(IdName, std::move(Args));
}

//===----------------------------------------------------------------------===//
// Ch.5 — if/then/else 表达式解析
// ifexpr ::= 'if' expression 'then' expression 'else' expression
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseIfExpr() {
  getNextToken(); // 消耗 'if'

  auto Cond = ParseExpression();
  if (!Cond)
    return nullptr;

  if (CurTok != tok_then)
    return LogError("expected 'then'");
  getNextToken(); // 消耗 'then'

  auto Then = ParseExpression();
  if (!Then)
    return nullptr;

  if (CurTok != tok_else)
    return LogError("expected 'else'");
  getNextToken(); // 消耗 'else'

  auto Else = ParseExpression();
  if (!Else)
    return nullptr;

  return std::make_unique<IfExprAST>(std::move(Cond),
                                      std::move(Then),
                                      std::move(Else));
}

//===----------------------------------------------------------------------===//
// Ch.5 — for/in 循环表达式解析
// forexpr ::= 'for' identifier '=' expr ',' expr [',' expr] 'in' expression
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseForExpr() {
  getNextToken(); // 消耗 'for'

  if (CurTok != tok_identifier)
    return LogError("expected identifier after 'for'");

  std::string IdName = IdentifierStr;
  getNextToken(); // 消耗循环变量名

  if (CurTok != '=')
    return LogError("expected '=' after 'for' variable");
  getNextToken(); // 消耗 '='

  // 起始值
  auto Start = ParseExpression();
  if (!Start)
    return nullptr;

  if (CurTok != ',')
    return LogError("expected ',' after 'for' start value");
  getNextToken(); // 消耗 ','

  // 结束条件
  auto End = ParseExpression();
  if (!End)
    return nullptr;

  // 步长（可选）
  ExprASTPtr Step;
  if (CurTok == ',') {
    getNextToken(); // 消耗 ','
    Step = ParseExpression();
    if (!Step)
      return nullptr;
  }

  if (CurTok != tok_in)
    return LogError("expected 'in' after 'for'");
  getNextToken(); // 消耗 'in'

  auto Body = ParseExpression();
  if (!Body)
    return nullptr;

  return std::make_unique<ForExprAST>(IdName,
                                       std::move(Start), std::move(End),
                                       std::move(Step),  std::move(Body));
}

//===----------------------------------------------------------------------===//
// Ch.7 — var/in 可变变量表达式解析
// varexpr ::= 'var' identifier ['=' expression]
//                   (',' identifier ['=' expression])*
//             'in' expression
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseVarExpr() {
  getNextToken(); // 消耗 'var'

  std::vector<std::pair<std::string, ExprASTPtr>> VarNames;

  // 至少需要一个变量名
  if (CurTok != tok_identifier)
    return LogError("expected identifier after 'var'");

  while (true) {
    std::string Name = IdentifierStr;
    getNextToken(); // 消耗变量名

    // 可选的初始化表达式
    ExprASTPtr Init;
    if (CurTok == '=') {
      getNextToken(); // 消耗 '='
      Init = ParseExpression();
      if (!Init)
        return nullptr;
    }
    VarNames.push_back({Name, std::move(Init)});

    if (CurTok != ',')
      break;
    getNextToken(); // 消耗 ','

    if (CurTok != tok_identifier)
      return LogError("expected identifier list after 'var'");
  }

  if (CurTok != tok_in)
    return LogError("expected 'in' keyword after 'var'");
  getNextToken(); // 消耗 'in'

  auto Body = ParseExpression();
  if (!Body)
    return nullptr;

  return std::make_unique<VarExprAST>(std::move(VarNames), std::move(Body));
}

//===----------------------------------------------------------------------===//
// Primary 表达式解析（分派到各具体解析函数）
// primary
//   ::= identifierexpr
//   ::= numberexpr
//   ::= parenexpr
//   ::= ifexpr        (Ch.5)
//   ::= forexpr       (Ch.5)
//   ::= varexpr       (Ch.7)
//===----------------------------------------------------------------------===//
static ExprASTPtr ParsePrimary() {
  switch (CurTok) {
  case tok_identifier: return ParseIdentifierExpr();
  case tok_number:     return ParseNumberExpr();
  case '(':            return ParseParenExpr();
  case tok_if:         return ParseIfExpr();
  case tok_for:        return ParseForExpr();
  case tok_var:        return ParseVarExpr();
  default:
    return LogError("unknown token when expecting an expression");
  }
}

//===----------------------------------------------------------------------===//
// Ch.6 — 一元运算符解析
// unary
//   ::= primary
//   ::= '!' unary
//   ::= '-' unary  (etc. — 任何用户注册过的一元运算符)
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseUnary() {
  // 若当前 token 不是 ASCII 运算符，或是已知的 primary 起始 token，
  // 则直接解析为 primary
  if (!isascii(CurTok) || CurTok == '(' || CurTok == ',')
    return ParsePrimary();

  // 保存运算符字符并消耗 token
  int Opc = CurTok;
  getNextToken();

  if (auto Operand = ParseUnary())
    return std::make_unique<UnaryExprAST>(static_cast<char>(Opc),
                                           std::move(Operand));
  return nullptr;
}

//===----------------------------------------------------------------------===//
// 二元运算符右侧解析（运算符优先级爬山算法）
// binoprhs ::= (op unary)*
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseBinOpRHS(int ExprPrec, ExprASTPtr LHS) {
  while (true) {
    int TokPrec = GetTokPrecedence();

    // 若当前运算符优先级低于上层期望，停止合并
    if (TokPrec < ExprPrec)
      return LHS;

    int BinOp = CurTok;
    getNextToken(); // 消耗运算符

    // 解析右侧一元/primary 表达式
    auto RHS = ParseUnary();
    if (!RHS)
      return nullptr;

    // 若下一运算符优先级更高，先递归解析右边
    int NextPrec = GetTokPrecedence();
    if (TokPrec < NextPrec) {
      RHS = ParseBinOpRHS(TokPrec + 1, std::move(RHS));
      if (!RHS)
        return nullptr;
    }

    // 合并 LHS 和 RHS
    LHS = std::make_unique<BinaryExprAST>(static_cast<char>(BinOp),
                                           std::move(LHS), std::move(RHS));
  }
}

//===----------------------------------------------------------------------===//
// 顶层表达式解析
// expression ::= unary binoprhs
//===----------------------------------------------------------------------===//
static ExprASTPtr ParseExpression() {
  auto LHS = ParseUnary();
  if (!LHS)
    return nullptr;
  return ParseBinOpRHS(0, std::move(LHS));
}

//===----------------------------------------------------------------------===//
// 函数原型解析（Ch.2 基础 + Ch.6 自定义运算符扩展）
//
// prototype
//   ::= id '(' id* ')'
//   ::= 'binary' LETTER number? '(' id id ')'     (Ch.6 自定义二元运算符)
//   ::= 'unary' LETTER '(' id ')'                 (Ch.6 自定义一元运算符)
//===----------------------------------------------------------------------===//
static std::unique_ptr<PrototypeAST> ParsePrototype() {
  std::string FnName;
  unsigned OperatorKind = 0; // 0=普通函数, 1=unary, 2=binary
  unsigned BinaryPrecedence = 30; // 默认优先级

  switch (CurTok) {
  // 普通函数名
  case tok_identifier:
    FnName = IdentifierStr;
    OperatorKind = 0;
    getNextToken();
    break;

  // Ch.6：一元运算符定义
  // 'unary' LETTER '(' id ')'
  case tok_unary:
    getNextToken();
    if (!isascii(CurTok))
      return LogErrorP("expected unary operator");
    FnName = "unary";
    FnName += static_cast<char>(CurTok);
    OperatorKind = 1;
    getNextToken();
    break;

  // Ch.6：二元运算符定义
  // 'binary' LETTER number? '(' id id ')'
  case tok_binary:
    getNextToken();
    if (!isascii(CurTok))
      return LogErrorP("expected binary operator");
    FnName = "binary";
    FnName += static_cast<char>(CurTok);
    OperatorKind = 2;
    getNextToken();
    // 可选优先级数字
    if (CurTok == tok_number) {
      if (NumVal < 1 || NumVal > 100)
        return LogErrorP("invalid precedence: must be 1..100");
      BinaryPrecedence = static_cast<unsigned>(NumVal);
      getNextToken();
    }
    break;

  default:
    return LogErrorP("expected function name in prototype");
  }

  // 参数列表
  if (CurTok != '(')
    return LogErrorP("expected '(' in prototype");

  std::vector<std::string> ArgNames;
  while (getNextToken() == tok_identifier)
    ArgNames.push_back(IdentifierStr);

  if (CurTok != ')')
    return LogErrorP("expected ')' in prototype");
  getNextToken(); // 消耗 ')'

  // 参数数量校验
  if (OperatorKind == 1 && ArgNames.size() != 1)
    return LogErrorP("invalid number of operands for unary operator");
  if (OperatorKind == 2 && ArgNames.size() != 2)
    return LogErrorP("invalid number of operands for binary operator");

  return std::make_unique<PrototypeAST>(FnName, std::move(ArgNames),
                                         OperatorKind != 0, BinaryPrecedence);
}

//===----------------------------------------------------------------------===//
// 顶层定义 / extern 解析
//===----------------------------------------------------------------------===//

/// ParseDefinition - 解析 def 函数定义
/// definition ::= 'def' prototype expression
static std::unique_ptr<FunctionAST> ParseDefinition() {
  getNextToken(); // 消耗 'def'
  auto Proto = ParsePrototype();
  if (!Proto)
    return nullptr;

  if (auto E = ParseExpression())
    return std::make_unique<FunctionAST>(std::move(Proto), std::move(E));
  return nullptr;
}

/// ParseExtern - 解析 extern 声明
/// external ::= 'extern' prototype
static std::unique_ptr<PrototypeAST> ParseExtern() {
  getNextToken(); // 消耗 'extern'
  return ParsePrototype();
}

/// ParseTopLevelExpr - 解析顶层表达式（匿名函数，用于 REPL）
/// toplevelexpr ::= expression
static std::unique_ptr<FunctionAST> ParseTopLevelExpr() {
  if (auto E = ParseExpression()) {
    // 包裹为匿名函数 __anon_expr()
    auto Proto = std::make_unique<PrototypeAST>(
        "__anon_expr", std::vector<std::string>());
    return std::make_unique<FunctionAST>(std::move(Proto), std::move(E));
  }
  return nullptr;
}

//===----------------------------------------------------------------------===//
// 顶层驱动：解析并打印 AST（REPL 循环）
// 可直接在 main() 中调用此函数替代教程中的 MainLoop()
//===----------------------------------------------------------------------===//

/// HandleDefinition - 解析并输出一个函数定义
/// Ch.6：若是二元运算符定义，同时注册其优先级
static void HandleDefinition() {
  if (auto FnAST = ParseDefinition()) {
    fprintf(stderr, "Parsed a function definition:\n");
    FnAST->dump();
    // Ch.6：动态注册用户自定义二元运算符的优先级
    const PrototypeAST *Proto = FnAST->getProto();
    if (Proto->isBinaryOp()) {
      BinopPrecedence[Proto->getOperatorName()] =
          Proto->getBinaryPrecedence();
      fprintf(stderr, "  [registered binary op '%c' with prec %u]\n",
              Proto->getOperatorName(), Proto->getBinaryPrecedence());
    }
    // TODO Ch.3: FnAST->codegen();
  } else {
    getNextToken(); // 跳过错误 token 继续解析
  }
}

/// HandleExtern - 解析并输出一个 extern 声明
static void HandleExtern() {
  if (auto ProtoAST = ParseExtern()) {
    fprintf(stderr, "Parsed an extern:\n");
    ProtoAST->dump();
    // TODO Ch.3: ProtoAST->codegen();
  } else {
    getNextToken();
  }
}

/// HandleTopLevelExpression - 解析并输出一个顶层表达式
static void HandleTopLevelExpression() {
  if (auto FnAST = ParseTopLevelExpr()) {
    fprintf(stderr, "Parsed a top-level expr:\n");
    FnAST->dump();
    // TODO Ch.4: JIT compile & execute
  } else {
    getNextToken();
  }
}

/// MainLoop - 主 REPL 循环
/// top ::= definition | external | expression | ';'
static void MainLoop() {
  fprintf(stderr, "ready> ");
  getNextToken(); // 读取第一个 token

  while (true) {
    fprintf(stderr, "ready> ");
    switch (CurTok) {
    case tok_eof:
      return; // 文件结束，退出
    case ';':
      getNextToken(); // 忽略顶层分号
      break;
    case tok_def:
      HandleDefinition();
      break;
    case tok_extern:
      HandleExtern();
      break;
    default:
      HandleTopLevelExpression();
      break;
    }
  }
}