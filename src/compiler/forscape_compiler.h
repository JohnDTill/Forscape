#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "code_parsenode_ops.h"
#include "forscape_common.h"
#include "ki_cas_native_float.h"
#include <atomic>

namespace Forscape {

class TypeSystem;
class ValueSystem;
struct Symbol;

class Compiler {
private:
    ModuleSharedResources& rsc_ref;
    const std::vector<ModuleSharedResources*>* module_resources = nullptr;
    const std::atomic<size_t>* cancel_counter = nullptr;
    size_t expected_gen = 0;

    Code::ParseTree& ast;
    TypeSystem& ts;
    ValueSystem& vs;

    ModuleSharedResources& rsc() noexcept { return rsc_ref; }
    bool isCancelled() const noexcept {
        return cancel_counter != nullptr
            && cancel_counter->load(std::memory_order_acquire) != expected_gen;
    }

public:
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile(
        const std::vector<ModuleSharedResources*>* module_resources = nullptr,
        const std::atomic<size_t>* cancel_counter = nullptr,
        size_t expected_gen = 0);

private:
    void importSymbolTypeAndValue(const Symbol* orig, TypeIndex& out_type, ValueIndex& out_val);
    TypeIndex cloneType(const TypeSystem& src_ts, const ValueSystem& src_vs, TypeIndex src_type);
    void error(const Typeset::Selection& selection, const std::string& msg);
    bool checkScalarFrom1x1Matrix(ParseNode pn);

    void increaseLexicalDepth();
    void decreaseLexicalDepth();

    TypeIndex typeTypeSpec(ParseNode pn);
    TypeIndex typeTypeSpecWithDimensions(TypeIndex base_type, ParseNode pn);
    void typeCheck(ParseNode pn, TypeIndex parent);
    void typeCheck(TypeIndex child, TypeIndex parent);

    void typeStmt(ParseNode pn);
    void typeAlgorithmStmt(ParseNode pn);
    void typeAssertStmt(ParseNode pn);
    void typeBlockStmt(ParseNode pn);
    void typeClassDeclaration(ParseNode pn);
    void typeConstDeclaration(ParseNode pn);
    void typeElementwiseAssignment(ParseNode pn);
    void typeFromImport(ParseNode pn);
    void typeImport(ParseNode pn);
    void checkImportDependencyError(ParseNode pn);
    void typeForStmt(ParseNode pn);
    void typeIfStmt(ParseNode pn);
    void typeIfElseStmt(ParseNode pn);
    void typeLetDeclaration(ParseNode pn);
    void typePrintStmt(ParseNode pn);
    void typeRangedForStmt(ParseNode pn);
    void typeReturnStmt(ParseNode pn);
    void typeReturnStmtEmpty(ParseNode pn);
    void typeSettingsStmt(ParseNode pn);
    void typeSwitchStmt(ParseNode pn);
    void typeSymDeclaration(ParseNode pn);
    void typeWhileStmt(ParseNode pn);

    void typeExprTop(ParseNode pn);
    void applyTopLevelIrrationalConversion(ParseNode pn);
    void typeExpr(ParseNode pn);
    void typeGroup(ParseNode pn);
    void typeAddition(ParseNode pn);
    void typeSubtraction(ParseNode pn);
    void typeUnaryMinus(ParseNode pn);
    void typeMultiplication(ParseNode pn);
    void typeCross(ParseNode pn);
    void typeDot(ParseNode pn);
    void typeDivision(ParseNode pn);
    void typeTranspose(ParseNode pn);
    void typeHat(ParseNode pn);
    void typeVee(ParseNode pn);
    void typePseudoInverse(ParseNode pn);
    void typeMatrixDimQuery(ParseNode pn);
    void typeDefiniteIntegral(ParseNode pn);
    void typeDerivative(ParseNode pn);
    void typeNorm(ParseNode pn);
    void typeSizedMatrix(ParseNode pn);
    void typeSlice(ParseNode pn);
    void typeSubscriptAccess(ParseNode pn);
    template<bool IsApprox> void typeApprox(ParseNode pn);
    void typeLogicalNot(ParseNode pn);
    template<bool IsAnd> void typeLogicalNary(ParseNode pn);
    template<bool IsEqual> void typeEquality(ParseNode pn);
    template<bool IsGreater> void typeOrdering(ParseNode pn);
    void typeUnaryMath(ParseNode pn);
    void typeBinaryMath(ParseNode pn);
    template<bool IsSum> void typeBigOp(ParseNode pn);
    void typeCases(ParseNode pn);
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
    void typeUnitVectorExplicit(ParseNode pn);

    TypeIndex typeTypeSpecifier(ParseNode pn);

    void typeCall(ParseNode pn);
    void typeAmbiguousParenthetical(ParseNode pn);
    void typeSingleCharMultProxy(ParseNode pn);
    void typeImplicitMultBinary(ParseNode pn, ParseNode lhs, ParseNode rhs);
    void typeClassConstructorCall(ParseNode pn, TypeIndex class_index);
    void typeFunctionCall(ParseNode pn, TypeIndex fn_index);
    void typeFunctionSetCall(ParseNode pn, TypeIndex fn_set);
    TypeIndex typeSingleFunctionCall(
        ParseNode pn, TypeIndex fn_index, bool type_args,
        bool allow_pending_recursion, bool& was_pending);

    void typeAccess(ParseNode pn);
    void typeModuleAccess(ParseNode pn);
    void typeObjectAccess(ParseNode pn, ParseNode field, TypeIndex obj_index);

    void refine(ParseNode pn, ValueIndex rows, ValueIndex cols);
    void refineMatrixLiteral(ParseNode pn, ValueIndex rows, ValueIndex cols);
    void refreshAfterRefine(ParseNode pn);

    ValueIndex getValue(ParseNode pn) const noexcept;
    void makeValue(ParseNode pn, ValueIndex val);

    ValueIndex blockRows(ParseNode pn) const noexcept;
    ValueIndex blockCols(ParseNode pn) const noexcept;
    ValueIndex blockRowsWithScalarExpansions(ParseNode pn) const noexcept;
    ValueIndex blockColsWithScalarExpansions(ParseNode pn) const noexcept;

    TypeIndex ret_type;
    TypeIndex current_fn_type;
    bool is_specialising_fn = false;
    bool request_refinement = false;
    size_t control_flow_depth = 0;
    std::vector<ValueIndex> col_dims;
    std::vector<ValueIndex> row_dims;
    std::vector<ValueIndex> expr_val_scratch;

    std::vector<TypeIndex> fn_invocation_arg_types;

    struct FuncInvocation {
        TypeIndex fn;  // The function being invoked
        size_t arg_start;  // The index in `function_invocation_arg_types` where positional arguments start
        const Compiler* typer  DEBUG_INIT_NULLPTR;  // Reference allowing map operations to read object
    };

    struct DeferredNestedDecl {
        TypeIndex fn_type;
        std::vector<TypeIndex> arg_types;
    };
    std::vector<DeferredNestedDecl>* active_deferred_decls = nullptr;

    ParseNode invoke(
        const FuncInvocation& invocation, bool is_declaration,
        bool allow_pending_recursion = false, bool* was_pending = nullptr);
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
