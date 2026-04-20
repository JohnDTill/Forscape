#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "forscape_common.h"

namespace Forscape {

class TypeSystem;

class Compiler {
private:
    ModuleSharedResources& rsc;
    Code::ParseTree& ast;
    TypeSystem& ts;

public:
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile();

private:
    void error(const Typeset::Selection& selection, const std::string& msg);

    void increaseLexicalDepth();
    void decreaseLexicalDepth();

    TypeIndex compileType(ParseNode pn);
    TypeIndex compileTypeWithDimensions(TypeIndex base_type, ParseNode pn);
    void typeCheck(ParseNode pn, TypeIndex parent);
    void typeCheck(TypeIndex child, TypeIndex parent);

    void compileStmt(ParseNode pn);
    void compileAlgorithmStmt(ParseNode pn);
    void compileBlockStmt(ParseNode pn);
    void compileClassDeclaration(ParseNode pn);
    void compileConstDeclaration(ParseNode pn);
    void compileIfStmt(ParseNode pn);
    void compileIfElseStmt(ParseNode pn);
    void compileLetDeclaration(ParseNode pn);
    void compilePrintStmt(ParseNode pn);
    void compileReturnStmt(ParseNode pn);
    void compileReturnStmtEmpty(ParseNode pn);
    void compileSettingsStmt(ParseNode pn);
    void compileSymDeclaration(ParseNode pn);

    void compileExpr(ParseNode pn);
    void compileAddition(ParseNode pn);
    void compileDecimal(ParseNode pn);
    void compileIdentifier(ParseNode pn);
    void compileImaginary(ParseNode pn);
    void compileInt(ParseNode pn);
    void compileIntegerScientificLiteral(ParseNode pn);
    void compileIrrationalValue(ParseNode pn);
    void compileRationalScientificLiteral(ParseNode pn);
    void compileReassignment(ParseNode pn);
    void compileString(ParseNode pn);
    TypeIndex compileTypeSpecifier(ParseNode pn);

    void compileCall(ParseNode pn);
    void compileClassConstructorCall(ParseNode pn, TypeIndex class_index);
    void compileFunctionCall(ParseNode pn, TypeIndex fn_index);

    void compileAccess(ParseNode pn);
    void compileObjectAccess(ParseNode pn, ParseNode field, TypeIndex obj_index);

    TypeIndex ret_type;

    std::vector<TypeIndex> fn_invocation_arg_types;

    struct FuncInvocation {
        TypeIndex fn;  // The function being invoked
        size_t arg_start;  // The index in `function_invocation_arg_types` where positional arguments start
        const Compiler* compiler  DEBUG_INIT_NULLPTR;  // Reference allowing map operations to read object
    };

    ParseNode invoke(const FuncInvocation& invocation, bool is_declaration);
    TypeIndex compileAlgBody(ParseNode fn, TypeIndex ret_constraint);

    size_t getNumInputTypes(TypeIndex fn) const noexcept;
    bool invocationEquality(const FuncInvocation& a, const FuncInvocation& b) const noexcept;
    size_t invocationHash(const FuncInvocation& invocation) const noexcept;
    struct InvocationEquality { bool operator()(const FuncInvocation& a, const FuncInvocation& b) const noexcept; };
    struct InvocationHash { size_t operator()(const FuncInvocation& invocation) const noexcept; };

    FORSCAPE_UNORDERED_MAP<FuncInvocation, ParseNode, InvocationHash, InvocationEquality> invoked_functions;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
