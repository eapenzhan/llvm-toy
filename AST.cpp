#include "AST.hpp"

//===----------------------------------------------------------------------===//
// Code Generation
//===----------------------------------------------------------------------===//

using namespace llvm;

static Value * value = new Value();

Value* NumberExprAST::codegen() { return value; }

Value* VariableExprAST::codegen() { return value; }

Value* BinaryExprAST::codegen() { return value; }

Value* CallExprAST::codegen() { return value; }

Value* PrototypeAST::codegen() { return value; }

Value* FunctionAST::codegen() { return value; }

Value* IfExprAST::codegen() { return value; }

Value* ForExprAST::codegen() { return value; }

Value* UnaryExprAST::codegen() { return value; }

Value* VarExprAST::codegen() { return value; }
