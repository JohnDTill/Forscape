#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "code_parsenode_ops.h"
#include "forscape_common.h"
#include "ki_cas_native_float.h"

namespace Forscape {

class TypeSystem;
class ValueSystem;

struct GlobalInfo;

class Compiler {
private:
    union {
        ModuleSharedResources* rsc;
        GlobalInfo* global_info;
    } sym_info;

    Code::ParseTree& ast;
    TypeSystem& ts;
    ValueSystem& vs;
    const bool is_module;

    ModuleSharedResources& rsc() noexcept {
        assert(is_module);
        return *sym_info.rsc;
    }

    GlobalInfo& info() noexcept {
        assert(!is_module);
        return *sym_info.global_info;
    }

public:
    Compiler(Code::ParseTree& ast, TypeSystem& ts, ValueSystem& vs, GlobalInfo& info) noexcept;
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile();

private:
    void error(const Typeset::Selection& selection, const std::string& msg);

    void increaseLexicalDepth();
    void decreaseLexicalDepth();

    TypeIndex typeTypeSpec(ParseNode pn);
    TypeIndex typeTypeSpecWithDimensions(TypeIndex base_type, ParseNode pn);
    void typeCheck(ParseNode pn, TypeIndex parent);
    void typeCheck(TypeIndex child, TypeIndex parent);

    void typeStmt(ParseNode pn);
    void typeAlgorithmStmt(ParseNode pn);
    void typeBlockStmt(ParseNode pn);
    void typeClassDeclaration(ParseNode pn);
    void typeConstDeclaration(ParseNode pn);
    void typeFromImport(ParseNode pn);
    void typeIfStmt(ParseNode pn);
    void typeIfElseStmt(ParseNode pn);
    void typeLetDeclaration(ParseNode pn);
    void typePrintStmt(ParseNode pn);
    void typeReturnStmt(ParseNode pn);
    void typeReturnStmtEmpty(ParseNode pn);
    void typeSettingsStmt(ParseNode pn);
    void typeSymDeclaration(ParseNode pn);

    void typeExprTop(ParseNode pn);
    void typeExpr(ParseNode pn);
    void typeAddition(ParseNode pn);
    void typeDecimal(ParseNode pn);
    void typeIdentifier(ParseNode pn);
    void typeIdentity(ParseNode pn);
    void typeSymImplicitDeclaration(ParseNode pn);
    void typeImaginary(ParseNode pn);
    void typeInt(ParseNode pn);
    void typeIntegerScientificLiteral(ParseNode pn);
    template<Code::Op op> void typeIrrationalValue(ParseNode pn, KiCAS2::FloatingPoint approx);
    void typeMatrix(ParseNode pn);
    void typeRationalScientificLiteral(ParseNode pn);
    void typeReassignment(ParseNode pn);
    void typeString(ParseNode pn);
    void typeUnitVector(ParseNode pn);

    TypeIndex typeTypeSpecifier(ParseNode pn);

    void typeCall(ParseNode pn);
    void typeClassConstructorCall(ParseNode pn, TypeIndex class_index);
    void typeFunctionCall(ParseNode pn, TypeIndex fn_index);

    void typeAccess(ParseNode pn);
    void typeModuleAccess(ParseNode pn);
    void typeObjectAccess(ParseNode pn, ParseNode field, TypeIndex obj_index);

    void refine(ParseNode pn, ValueIndex rows, ValueIndex cols);
    void refineMatrixLiteral(ParseNode pn, ValueIndex rows, ValueIndex cols);

    ValueIndex getValue(ParseNode pn) const noexcept;
    void makeValue(ParseNode pn, ValueIndex val);

    ValueIndex blockRows(ParseNode pn) const noexcept;
    ValueIndex blockCols(ParseNode pn) const noexcept;
    ValueIndex blockRowsWithScalarExpansions(ParseNode pn) const noexcept;
    ValueIndex blockColsWithScalarExpansions(ParseNode pn) const noexcept;

    TypeIndex ret_type;
    bool is_specialising_fn = false;
    bool request_refinement = false;
    std::vector<ValueIndex> col_dims;
    std::vector<ValueIndex> row_dims;

    std::vector<TypeIndex> fn_invocation_arg_types;

    struct FuncInvocation {
        TypeIndex fn;  // The function being invoked
        size_t arg_start;  // The index in `function_invocation_arg_types` where positional arguments start
        const Compiler* typer  DEBUG_INIT_NULLPTR;  // Reference allowing map operations to read object
    };

    ParseNode invoke(const FuncInvocation& invocation, bool is_declaration);
    TypeIndex typeAlgBody(ParseNode fn, TypeIndex ret_constraint);

    size_t getNumInputTypes(TypeIndex fn) const noexcept;
    bool invocationEquality(const FuncInvocation& a, const FuncInvocation& b) const noexcept;
    size_t invocationHash(const FuncInvocation& invocation) const noexcept;
    struct InvocationEquality { bool operator()(const FuncInvocation& a, const FuncInvocation& b) const noexcept; };
    struct InvocationHash { size_t operator()(const FuncInvocation& invocation) const noexcept; };

    FORSCAPE_UNORDERED_MAP<FuncInvocation, ParseNode, InvocationHash, InvocationEquality> invoked_functions;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
