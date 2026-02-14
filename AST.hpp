#pragma once
//===----------------------------------------------------------------------===//
// Kaleidoscope AST 节点定义
//
// 所有节点均继承自 ExprAST，每个节点对应一种语言构造。
// codegen() 接口留空（stub），供后续教程章节填充 LLVM IR 生成逻辑。
//
// 节点列表：
//   ExprAST         - 基类
//   NumberExprAST   - 数字字面量                    (Ch.2)
//   VariableExprAST - 变量引用                      (Ch.2)
//   BinaryExprAST   - 二元运算符表达式              (Ch.2)
//   CallExprAST     - 函数调用                      (Ch.2)
//   PrototypeAST    - 函数原型（名称+参数列表）      (Ch.2)
//   FunctionAST     - 函数定义                      (Ch.2)
//   IfExprAST       - if/then/else 表达式           (Ch.5)
//   ForExprAST      - for/in 循环表达式             (Ch.5)
//   UnaryExprAST    - 一元运算符表达式              (Ch.6)
//   VarExprAST      - var/in 可变变量表达式         (Ch.7)
//===----------------------------------------------------------------------===//

#include <memory>
#include <string>
#include <vector>
#include <utility>

// 前向声明：codegen() 在后续章节引入 LLVM 时才实现，这里用 stub
namespace llvm { class Value {}; }

// static std::unique_ptr<LLVMContext> The Context

//===----------------------------------------------------------------------===//
// 基类：所有表达式 AST 节点的父类
//===----------------------------------------------------------------------===//
class ExprAST {
public:
  virtual ~ExprAST() = default;

  /// codegen() - 生成 LLVM IR，返回对应的 llvm::Value*
  /// 在 Ch.3 之前此方法为纯虚函数占位；实现放在 codegen 阶段
  virtual llvm::Value *codegen() = 0;

  /// dump() - 调试用：打印 AST 结构（缩进层级由 indent 控制）
  virtual void dump(int indent = 0) const = 0;

protected:
  /// 辅助：打印缩进
  static void printIndent(int n) {
    for (int i = 0; i < n; ++i) fprintf(stderr, "  ");
  }
};

using ExprASTPtr = std::unique_ptr<ExprAST>;

//===----------------------------------------------------------------------===//
// Ch.2 — 数字字面量：42.0、3.14 等
// 语法：number
//===----------------------------------------------------------------------===//
class NumberExprAST : public ExprAST {
  double Val;
public:
  explicit NumberExprAST(double Val) : Val(Val) {}

  double getValue() const { return Val; }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "Number(%g)\n", Val);
  }
};

//===----------------------------------------------------------------------===//
// Ch.2 — 变量引用：x、y、result 等
// 语法：identifier
//===----------------------------------------------------------------------===//
class VariableExprAST : public ExprAST {
  std::string Name;
public:
  explicit VariableExprAST(const std::string &Name) : Name(Name) {}

  const std::string &getName() const { return Name; }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "Variable(%s)\n", Name.c_str());
  }
};

//===----------------------------------------------------------------------===//
// Ch.2 — 二元运算符：+、-、*、< 以及用户自定义运算符 (Ch.6)
// 语法：expr op expr
//===----------------------------------------------------------------------===//
class BinaryExprAST : public ExprAST {
  char          Op;   ///< 运算符字符，如 '+', '-', '*', '<'
  ExprASTPtr    LHS;
  ExprASTPtr    RHS;
public:
  BinaryExprAST(char Op, ExprASTPtr LHS, ExprASTPtr RHS)
      : Op(Op), LHS(std::move(LHS)), RHS(std::move(RHS)) {}

  char getOp()           const { return Op; }
  ExprAST *getLHS()      const { return LHS.get(); }
  ExprAST *getRHS()      const { return RHS.get(); }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "BinaryOp('%c')\n", Op);
    LHS->dump(indent + 1);
    RHS->dump(indent + 1);
  }
};

//===----------------------------------------------------------------------===//
// Ch.2 — 函数调用：foo(x, y+1)
// 语法：identifier '(' expr* ')'
//===----------------------------------------------------------------------===//
class CallExprAST : public ExprAST {
  std::string                 Callee;
  std::vector<ExprASTPtr>     Args;
public:
  CallExprAST(const std::string &Callee, std::vector<ExprASTPtr> Args)
      : Callee(Callee), Args(std::move(Args)) {}

  const std::string &getCallee()              const { return Callee; }
  const std::vector<ExprASTPtr> &getArgs()    const { return Args; }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "Call(%s)\n", Callee.c_str());
    for (auto &arg : Args)
      arg->dump(indent + 1);
  }
};

//===----------------------------------------------------------------------===//
// Ch.2 — 函数原型：def foo(x y z) 的 foo(x y z) 部分
// 也用于 extern 声明。
// Ch.6 扩展：支持用户自定义运算符（binary/unary + 优先级）
//===----------------------------------------------------------------------===//
class PrototypeAST {
  std::string              Name;
  std::vector<std::string> Args;

  // Ch.6：自定义运算符支持
  bool IsOperator;    ///< 是否为运算符定义
  unsigned Precedence; ///< 二元运算符优先级（unary 忽略此字段）

public:
  PrototypeAST(const std::string &Name,
               std::vector<std::string> Args,
               bool IsOperator = false,
               unsigned Prec = 0)
      : Name(Name), Args(std::move(Args)),
        IsOperator(IsOperator), Precedence(Prec) {}

  const std::string &getName()              const { return Name; }
  const std::vector<std::string> &getArgs() const { return Args; }
  bool isUnaryOp()  const { return IsOperator && Args.size() == 1; }
  bool isBinaryOp() const { return IsOperator && Args.size() == 2; }

  /// 返回运算符字符（仅当 isUnaryOp() 或 isBinaryOp() 为真时有效）
  char getOperatorName() const {
    return Name[Name.size() - 1];
  }

  unsigned getBinaryPrecedence() const { return Precedence; }

  llvm::Value *codegen();  // 实际上返回 llvm::Function*，但为统一接口先用 Value*

  void dump(int indent = 0) const {
    for (int i = 0; i < indent; ++i) fprintf(stderr, "  ");
    fprintf(stderr, "Prototype(%s", Name.c_str());
    for (auto &a : Args) fprintf(stderr, " %s", a.c_str());
    if (IsOperator)
      fprintf(stderr, " [op prec=%u]", Precedence);
    fprintf(stderr, ")\n");
  }
};

//===----------------------------------------------------------------------===//
// Ch.2 — 函数定义：def foo(x y) x+y
// 语法：'def' prototype expr
//===----------------------------------------------------------------------===//
class FunctionAST {
  std::unique_ptr<PrototypeAST> Proto;
  ExprASTPtr                    Body;
public:
  FunctionAST(std::unique_ptr<PrototypeAST> Proto, ExprASTPtr Body)
      : Proto(std::move(Proto)), Body(std::move(Body)) {}

  const PrototypeAST *getProto() const { return Proto.get(); }
  ExprAST            *getBody()  const { return Body.get(); }

  llvm::Value *codegen(); // 返回 llvm::Function*

  void dump(int indent = 0) const {
    for (int i = 0; i < indent; ++i) fprintf(stderr, "  ");
    fprintf(stderr, "Function\n");
    Proto->dump(indent + 1);
    Body->dump(indent + 1);
  }
};

//===----------------------------------------------------------------------===//
// Ch.5 — if/then/else 表达式
// 语法：'if' cond 'then' then_expr 'else' else_expr
//===----------------------------------------------------------------------===//
class IfExprAST : public ExprAST {
  ExprASTPtr Cond;
  ExprASTPtr Then;
  ExprASTPtr Else;
public:
  IfExprAST(ExprASTPtr Cond, ExprASTPtr Then, ExprASTPtr Else)
      : Cond(std::move(Cond)), Then(std::move(Then)), Else(std::move(Else)) {}

  ExprAST *getCond() const { return Cond.get(); }
  ExprAST *getThen() const { return Then.get(); }
  ExprAST *getElse() const { return Else.get(); }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "If\n");
    printIndent(indent + 1); fprintf(stderr, "[cond]\n");
    Cond->dump(indent + 2);
    printIndent(indent + 1); fprintf(stderr, "[then]\n");
    Then->dump(indent + 2);
    printIndent(indent + 1); fprintf(stderr, "[else]\n");
    Else->dump(indent + 2);
  }
};

//===----------------------------------------------------------------------===//
// Ch.5 — for/in 循环表达式
// 语法：'for' var '=' start ',' end [',' step] 'in' body
// 循环变量在 body 内可见，整个表达式求值结果为 0.0
//===----------------------------------------------------------------------===//
class ForExprAST : public ExprAST {
  std::string VarName;  ///< 循环变量名
  ExprASTPtr  Start;    ///< 初始值
  ExprASTPtr  End;      ///< 结束条件
  ExprASTPtr  Step;     ///< 步长（可选，为 nullptr 时默认 1.0）
  ExprASTPtr  Body;     ///< 循环体
public:
  ForExprAST(const std::string &VarName,
             ExprASTPtr Start, ExprASTPtr End,
             ExprASTPtr Step,  ExprASTPtr Body)
      : VarName(VarName), Start(std::move(Start)), End(std::move(End)),
        Step(std::move(Step)), Body(std::move(Body)) {}

  const std::string &getVarName() const { return VarName; }
  ExprAST *getStart() const { return Start.get(); }
  ExprAST *getEnd()   const { return End.get(); }
  ExprAST *getStep()  const { return Step.get(); }  // 可能为 nullptr
  ExprAST *getBody()  const { return Body.get(); }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "For(%s)\n", VarName.c_str());
    printIndent(indent + 1); fprintf(stderr, "[start]\n");
    Start->dump(indent + 2);
    printIndent(indent + 1); fprintf(stderr, "[end]\n");
    End->dump(indent + 2);
    if (Step) {
      printIndent(indent + 1); fprintf(stderr, "[step]\n");
      Step->dump(indent + 2);
    }
    printIndent(indent + 1); fprintf(stderr, "[body]\n");
    Body->dump(indent + 2);
  }
};

//===----------------------------------------------------------------------===//
// Ch.6 — 一元运算符表达式（用户自定义）
// 语法：unaryop expr
//===----------------------------------------------------------------------===//
class UnaryExprAST : public ExprAST {
  char       Opcode;   ///< 运算符字符
  ExprASTPtr Operand;
public:
  UnaryExprAST(char Opcode, ExprASTPtr Operand)
      : Opcode(Opcode), Operand(std::move(Operand)) {}

  char      getOpcode()  const { return Opcode; }
  ExprAST  *getOperand() const { return Operand.get(); }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "Unary('%c')\n", Opcode);
    Operand->dump(indent + 1);
  }
};

//===----------------------------------------------------------------------===//
// Ch.7 — var/in 可变变量表达式
// 语法：'var' name ['=' init] (',' name ['=' init])* 'in' body
// 引入一组局部可变变量，在 body 中可用 '=' 赋值
//===----------------------------------------------------------------------===//
class VarExprAST : public ExprAST {
  /// 变量名 -> 初始化表达式（init 可为 nullptr，表示默认初始化为 0.0）
  std::vector<std::pair<std::string, ExprASTPtr>> VarNames;
  ExprASTPtr Body;
public:
  VarExprAST(std::vector<std::pair<std::string, ExprASTPtr>> VarNames,
             ExprASTPtr Body)
      : VarNames(std::move(VarNames)), Body(std::move(Body)) {}

  const std::vector<std::pair<std::string, ExprASTPtr>> &getVarNames() const {
    return VarNames;
  }
  ExprAST *getBody() const { return Body.get(); }

  llvm::Value *codegen() override;

  void dump(int indent = 0) const override {
    printIndent(indent);
    fprintf(stderr, "Var\n");
    for (auto &v : VarNames) {
      printIndent(indent + 1);
      fprintf(stderr, "%s =\n", v.first.c_str());
      if (v.second)
        v.second->dump(indent + 2);
      else {
        printIndent(indent + 2);
        fprintf(stderr, "(default 0.0)\n");
      }
    }
    printIndent(indent + 1); fprintf(stderr, "[body]\n");
    Body->dump(indent + 2);
  }
};