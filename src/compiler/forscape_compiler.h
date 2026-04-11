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
    void typeCheck(ParseNode pn, TypeIndex parent);

    void compileStmt(ParseNode pn);
    void compileAlgorithmStmt(ParseNode pn);
    void compileBlockStmt(ParseNode pn);
    void compileClassDeclaration(ParseNode pn);
    void compileConstDeclaration(ParseNode pn);
    void compileIfStmt(ParseNode pn);
    void compilePrintStmt(ParseNode pn);
    void compileReturnStmt(ParseNode pn);
    void compileReturnStmtEmpty(ParseNode pn);
    void compileSettingsStmt(ParseNode pn);

    void compileExpr(ParseNode pn);
    void compileAddition(ParseNode pn);
    void compileDecimal(ParseNode pn);
    void compileIdentifier(ParseNode pn);
    void compileImaginary(ParseNode pn);
    void compileInt(ParseNode pn);
    void compileIntegerScientificLiteral(ParseNode pn);
    void compileIrrationalValue(ParseNode pn);
    void compileLetDeclaration(ParseNode pn);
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

    std::vector<TypeIndex> function_invocation_arg_types;

    struct FunctionInvocation {
        TypeIndex fn;  // The original generic function being invoked
        size_t nargs;  // The number of positional arguments
        size_t arg_start;  // The index in `function_invocation_arg_types` where positional arguments start
        const Compiler* compiler  DEBUG_INIT_NULLPTR;  // Reference allowing map operations to read object
    };

    struct InvocationEquality { bool operator()(size_t a, size_t b) const noexcept; };
    struct InvocationHash { size_t operator()(size_t a) const noexcept; };
    static bool areSignaturesEqual(size_t a, size_t b) noexcept;
    static size_t hashSignature(size_t in) noexcept;

    FORSCAPE_UNORDERED_MAP<size_t, size_t, InvocationHash, InvocationEquality> invoked_functions;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
