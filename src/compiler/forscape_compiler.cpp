#include "forscape_compiler.h"

#include "forscape_thread_shared_resources.h"
#include "forscape_typesystem.h"

#include "forscape_module.h"
#include "ki_cas_native_integer.h"
#include "typeset_settings.h"

namespace Forscape {

Compiler::Compiler(ModuleSharedResources& rsc) noexcept
    : rsc_ref(rsc), ast(rsc.parse_tree), ts(rsc.ts), vs(rsc.vs) {}

void Compiler::compile(
        const std::vector<ModuleSharedResources*>* module_resources,
        const std::atomic<size_t>* cancel_counter,
        size_t expected_gen) {
    this->module_resources = module_resources;
    this->cancel_counter = cancel_counter;
    this->expected_gen = expected_gen;
    ret_type = TypeSystem::UNKNOWN;
    current_fn_type = TypeSystem::INVALID;
    typeStmt(ast.root);

    if(!isCancelled()){
        for(const Symbol* sym : rsc().symbols()){
            if(!ts.isMatrix(sym->type)) continue;
            rsc().symbol_table.formatMatrix(*sym);
        }
    }
    this->module_resources = nullptr;
    this->cancel_counter = nullptr;
}

TypeIndex Compiler::cloneType(const TypeSystem& src_ts, const ValueSystem& src_vs, TypeIndex src_type) {
    switch(src_ts.getTypeKindIndex(src_type)){
        case TKI_Bool: return TypeSystem::BOOLEAN;
        case TKI_DenseMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_DenseMatrix);
        case TKI_List: return ts.list(cloneType(src_ts, src_vs, src_ts.listElementType(src_type)));
        case TKI_Module: return TypeSystem::MODULE;
        case TKI_Scalar: return src_type;
        case TKI_SparseMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_SparseMatrix);
        case TKI_String: return TypeSystem::STRING;
        case TKI_SymBool: return TypeSystem::SYMBOLIC_BOOL;
        case TKI_SymMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_SymMatrix);
        case TKI_Unknown: return TypeSystem::UNKNOWN;
        case TKI_Void: return TypeSystem::VOID;
        default: return TypeSystem::UNKNOWN;
    }
}

void Compiler::importSymbolTypeAndValue(const Symbol* orig, TypeIndex& out_type, ValueIndex& out_val) {
    out_type = TypeSystem::UNKNOWN;
    out_val = ValueSystem::UNKNOWN;
    if(orig == nullptr) return;

    if(orig->module_id == rsc().module_id){
        out_type = orig->type;
        out_val = orig->value;
        return;
    }

    if(module_resources == nullptr || orig->module_id >= module_resources->size()) return;
    ModuleSharedResources* orig_rsc = (*module_resources)[orig->module_id];
    if(orig_rsc == nullptr) return;

    out_type = cloneType(orig_rsc->ts, orig_rsc->vs, orig->type);
    if(orig->value != ValueSystem::UNKNOWN)
        out_val = vs.clone(orig_rsc->vs, orig->value);
}

void Compiler::error(const Typeset::Selection& selection, const std::string& msg) {
    rsc().addThreadsafeError(Error(selection, msg));
}

bool Compiler::checkScalarFrom1x1Matrix(ParseNode pn) {
    const ScalarFrom1X1MatrixOption opt = rsc().settings.getScalarFrom1X1MatrixOption();
    if(opt == ScalarFrom1X1MatrixOption::IGNORE) return true;
    if(opt == ScalarFrom1X1MatrixOption::WARN){
        rsc().addThreadsafeWarning(Error(
            ast.getSelection(pn),
            "Implicit conversion from 1×1 matrix to scalar\n"
            "(Choose setting \"Scalar from 1x1 matrix\" as \"Ignore\" to allow without warning.)"));
        return true;
    }
    error(
        ast.getSelection(pn),
        "Implicit conversion from 1×1 matrix to scalar\n"
        "(Choose setting \"Scalar from 1x1 matrix\" as \"Ignore\" or \"Warn\" to allow.)");
    return false;
}

void Compiler::increaseLexicalDepth() {
    rsc().settings.enterScope();
}

void Compiler::decreaseLexicalDepth() {
    rsc().settings.leaveScope();
}

TypeIndex Compiler::typeTypeSpec(ParseNode pn) {
    switch (ast.getOp(pn)){
        case Code::OP_BOOLEANS: return TypeSystem::BOOLEAN;
        case Code::OP_FLOATS: return typeTypeSpecWithDimensions(TypeSystem::FLOAT, pn);
        case Code::OP_INTEGERS: return typeTypeSpecWithDimensions(TypeSystem::INT, pn);
        case Code::OP_RATIONALS: return typeTypeSpecWithDimensions(TypeSystem::RATIONAL, pn);
        case Code::OP_REALS: return typeTypeSpecWithDimensions(TypeSystem::REAL, pn);
        case Code::OP_COMPLEX_NUMS: return typeTypeSpecWithDimensions(TypeSystem::COMPLEX, pn);
        case Code::OP_COMPLEX_WRAPPER: return ts.wrapComplex(typeTypeSpec(ast.child(pn)));

        default:
            error(ast.getSelection(pn), "unknown type " + std::to_string(ast.getOp(pn)));
            return TypeSystem::UNKNOWN;
    }
}

TypeIndex Compiler::typeTypeSpecWithDimensions(TypeIndex base_type, ParseNode pn) {
    const size_t nargs = ast.getNumArgs(pn);
    switch(nargs){
        case 0: return base_type;
        case 1:{
            ParseNode rows_pn = ast.child(pn);
            typeExprTop(rows_pn);
            TypeIndex t = ast.getInferredType(rows_pn);
            if(t == TypeSystem::UNKNOWN) return TypeSystem::UNKNOWN;
            if(!ts.isInteger(t)){
                std::string err = "Dimension must be integer, found type \"";
                ts.writeType(t, err);
                err += '"';
                error(ast.getSelection(rows_pn), err);
                return TypeSystem::UNKNOWN;
            }

            ValueIndex v = getValue(rows_pn);
            if(v == ValueSystem::UNKNOWN){
                error(ast.getSelection(rows_pn), "Dimension not resolved at compile time");
                return TypeSystem::UNKNOWN;
            }

            return ts.matrix(base_type, v, ValueSystem::ONE);
        }
        case 2:{
            ParseNode rows_pn = ast.lhs(pn);
            ParseNode cols_pn = ast.rhs(pn);
            typeExprTop(rows_pn);
            typeExprTop(cols_pn);

            TypeIndex t_rows = ast.getInferredType(rows_pn);
            if(t_rows == TypeSystem::UNKNOWN) return TypeSystem::UNKNOWN;
            if(!ts.isInteger(t_rows)){
                std::string err = "Dimension must be integer, found type \"";
                ts.writeType(t_rows, err);
                err += '"';
                error(ast.getSelection(rows_pn), err);
                return TypeSystem::UNKNOWN;
            }

            TypeIndex t_cols = ast.getInferredType(cols_pn);
            if(t_cols == TypeSystem::UNKNOWN) return TypeSystem::UNKNOWN;
            if(!ts.isInteger(t_cols)){
                std::string err = "Dimension must be integer, found type \"";
                ts.writeType(t_cols, err);
                err += '"';
                error(ast.getSelection(cols_pn), err);
                return TypeSystem::UNKNOWN;
            }

            ValueIndex v_rows = getValue(rows_pn);
            if(v_rows == ValueSystem::UNKNOWN){
                error(ast.getSelection(rows_pn), "Dimension not resolved at compile time");
                return TypeSystem::UNKNOWN;
            }

            ValueIndex v_cols = getValue(cols_pn);
            if(v_cols == ValueSystem::UNKNOWN){
                error(ast.getSelection(cols_pn), "Dimension not resolved at compile time");
                return TypeSystem::UNKNOWN;
            }

            return ts.matrix(base_type, v_rows, v_cols);
        }

        default: assert(false); return TypeSystem::UNKNOWN;  // EVENTUALLY: support tensors
    }
}

void Compiler::typeCheck(ParseNode pn, TypeIndex parent) {
    typeExprTop(pn);
    TypeIndex node_type = ast.getInferredType(pn);
    if(ts.isSubtype(node_type, parent)) return;
    if(ts.is1x1Matrix(node_type) &&
       ts.getTypeKindIndex(parent) == TKI_Scalar &&
       ts.isSubtype(ts.matEType(node_type), parent)){
        checkScalarFrom1x1Matrix(pn);
        return;
    }
    ts.resetError();
    std::string err_msg = "type \"";
    ts.writeType(node_type, err_msg);
    err_msg += "\" is not a subtype of \"";
    ts.writeType(parent, err_msg);
    err_msg += '"';
    error(ast.getSelection(pn), err_msg);
}

void Compiler::typeStmt(ParseNode pn) {
    if(pn == nullptr || isCancelled()) return;
    switch (ast.getOp(pn)) {
        case Code::OP_ALGORITHM: typeAlgorithmStmt(pn); break;
        case Code::OP_ASSERT: typeAssertStmt(pn); break;
        case Code::OP_ASSIGN: typeExprTop(ast.rhs(pn)); break;
        case Code::OP_BLOCK: typeBlockStmt(pn); break;
        case Code::OP_BREAK: break;
        case Code::OP_CLASS: typeClassDeclaration(pn); break;
        case Code::OP_CONTINUE: break;
        case Code::OP_ELEMENTWISE_ASSIGNMENT: typeElementwiseAssignment(pn); break;
        case Code::OP_EQUAL: typeConstDeclaration(pn); break;
        case Code::OP_ERROR: break;
        case Code::OP_EXPR_STMT: typeExprTop(ast.child(pn)); break;
        case Code::OP_FOR: typeForStmt(pn); break;
        case Code::OP_FROM_IMPORT: typeFromImport(pn); break;
        case Code::OP_IF: typeIfStmt(pn); break;
        case Code::OP_IF_ELSE: typeIfElseStmt(pn); break;
        case Code::OP_IMPORT: typeImport(pn); break;
        case Code::OP_LET: typeLetDeclaration(pn); break;
        case Code::OP_LEXICAL_SCOPE: typeBlockStmt(pn); break;
        case Code::OP_PRINT: typePrintStmt(pn); break;
        case Code::OP_RANGED_FOR: typeRangedForStmt(pn); break;
        case Code::OP_REASSIGN: typeReassignment(pn); break;
        case Code::OP_RETURN: typeReturnStmt(pn); break;
        case Code::OP_RETURN_EMPTY: typeReturnStmtEmpty(pn); break;
        case Code::OP_SETTINGS_UPDATE: typeSettingsStmt(pn); break;
        case Code::OP_SWITCH: typeSwitchStmt(pn); break;
        case Code::OP_SYM: typeSymDeclaration(pn); break;
        case Code::OP_WHILE: typeWhileStmt(pn); break;
        default: error(ast.getSelection(pn), "type checking not implemented for this stmt " + std::to_string(ast.getOp(pn)));
            // EVENTUALLY: this should use lifted source for selection
    }
}

void Compiler::typeAlgorithmStmt(ParseNode pn) {
    const bool is_alg = (ast.getOp(pn) == Code::OP_ALGORITHM);
    assert(is_alg || ast.getOp(pn) == Code::OP_LAMBDA);

    ParseNode val_cap = ast.valCapList(pn);
    const size_t nvalcap = ast.valListSize(val_cap);

    ParseNode ref_cap = ast.refCapList(pn);
    const size_t ref_cap_frame = ast.getRefCapFrame(ref_cap);
    const size_t nrefcap = rsc().symbol_table.numRefCap(ref_cap_frame);

    TypeIndex fn_type = ast.getInferredType(pn);
    if(ts.getTypeKindIndex(fn_type) != TKI_Function || (is_specialising_fn && (nvalcap > 0 || nrefcap > 0))){
        fn_type = ts.createFunction(pn, nvalcap, nrefcap);
        ts.setReturnType(fn_type, TypeSystem::ALG_NOT_COMPILED);
    }

    ParseNode params = ast.paramList(pn);
    const size_t nparams = ast.getNumArgs(params);

    const size_t ntypes = nrefcap + nvalcap + nparams;  // Total number of types used to invoke the function

    if(is_alg){
        ParseNode id = ast.algName(pn);
        if(ast.getOp(id) == Code::OP_IDENTIFIER){
            ast.setInferredType(id, fn_type);
            if(Symbol* sym = ast.getSym(id)) sym->type = fn_type;
        }
    }
    ast.setInferredType(pn, fn_type);

    FuncInvocation invocation;
    invocation.typer = this;
    invocation.fn = fn_type;
    invocation.arg_start = fn_invocation_arg_types.size();
    fn_invocation_arg_types.insert(fn_invocation_arg_types.end(), ntypes, TypeSystem::UNKNOWN);

    if(val_cap != nullptr){
        for(size_t i = 0; i < nvalcap; i++){
            ParseNode arg = ast.arg(val_cap, i);
            if(ast.getOp(arg) != Code::OP_IDENTIFIER) continue;
            Symbol* captured_symbol = ast.getSym(arg);
            if(captured_symbol == nullptr) continue;
            const Symbol* shadowed_symbol = captured_symbol->shadowedVar();
            if(shadowed_symbol == nullptr) continue;
            TypeIndex type = shadowed_symbol->type;
            if(type == TypeSystem::UNINITIALISED || type == TypeSystem::INVALID) type = TypeSystem::UNKNOWN;
            captured_symbol->type = type;
            ast.setInferredType(arg, type);
            ts.setValCapType(fn_type, i, type);
            fn_invocation_arg_types[invocation.arg_start + nparams + i] = type;
        }
    }

    for(size_t i = 0; i < nrefcap; i++){
        const size_t symbol_index = rsc().symbol_table.refCapSymIndex(ref_cap_frame, i);
        TypeIndex type = rsc().symbols()[symbol_index]->type;
        if(type == TypeSystem::UNINITIALISED || type == TypeSystem::INVALID) type = TypeSystem::UNKNOWN;
        ts.setRefCapType(fn_type, i, type);
        fn_invocation_arg_types[invocation.arg_start + nparams + nvalcap + i] = type;
    }

    for(size_t i = 0; i < nparams; i++){
        ParseNode param = ast.arg(params, i);
        const Code::Op op = ast.getOp(param);

        if(op == Code::OP_EQUAL){
            ParseNode default_arg = ast.arg<1>(param);
            typeExpr(default_arg);
            ParseNode lhs = ast.arg<0>(param);
            if(ast.getOp(lhs) == Code::OP_IN){
                // The default arg is not used for typing, it is only type checked,
                // because we do not know that the default arg will be used.
                TypeIndex annotated_type = typeTypeSpecifier(lhs);
                fn_invocation_arg_types[invocation.arg_start + i] = annotated_type;
                typeCheck(default_arg, annotated_type);
            }
        }else if(op == Code::OP_IN){
            TypeIndex annotated_type = typeTypeSpecifier(param);
            fn_invocation_arg_types[invocation.arg_start + i] = annotated_type;
        }
    }

    // Set return type if not previously typed
    if(ts.getReturnType(fn_type) == TypeSystem::ALG_NOT_COMPILED){
        ParseNode ret_constraint = is_alg ? ast.algRetType(pn) : nullptr;
        if(ret_constraint != nullptr){
            TypeIndex type = typeTypeSpec(ret_constraint);
            ast.setInferredType(ret_constraint, type);
            ts.setReturnType(fn_type, type);
        }else{
            ts.setReturnType(fn_type, TypeSystem::UNINITIALISED);
        }
    }

    if(active_deferred_decls != nullptr){
        std::vector<TypeIndex> saved_args(
            fn_invocation_arg_types.begin() + static_cast<ptrdiff_t>(invocation.arg_start),
            fn_invocation_arg_types.end());
        fn_invocation_arg_types.resize(invocation.arg_start);
        active_deferred_decls->push_back({fn_type, std::move(saved_args)});
        return;
    }

    invoke(invocation, true);
}

void Compiler::typeBlockStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_BLOCK || ast.getOp(pn) == Code::OP_LEXICAL_SCOPE);
    increaseLexicalDepth();
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++) typeStmt(ast.arg(pn, i));
    decreaseLexicalDepth();
}

void Compiler::typeAssertStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ASSERT);
    ParseNode expr = ast.child(pn);
    if(expr == nullptr) return;
    typeExprTop(expr);

    const TypeIndex cond_type = ast.getInferredType(expr);
    const TypeKindIndex kind = ts.getTypeKindIndex(cond_type);
    if(kind != TKI_Bool && kind != TKI_Unknown){
        std::string err_msg = "Assertion condition must be Boolean, not type \"";
        ts.writeType(cond_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(expr), err_msg);
        return;
    }

    const ValueIndex val = getValue(expr);
    if(control_flow_depth == 0 && val != ValueSystem::UNKNOWN && vs.isFalse(val)){
        error(ast.getSelection(pn), "Assertion failed");
    }
}

void Compiler::typeClassDeclaration(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CLASS);

    ParseNode name = ast.className(pn);
    ParseNode parents = ast.parentList(pn);
    ParseNode members = ast.memberList(pn);

    const size_t num_members = ast.getNumArgs(members);
    for(size_t i = 0; i < num_members; i++)
        typeStmt(ast.arg(members, i));

    if(Symbol* sym = ast.getSym(name)){
        const size_t class_index = rsc().symbol_table.getIndex(sym);
        sym->type = ts.createClass(class_index);
    }
}

void Compiler::typeConstDeclaration(ParseNode pn) {
    ParseNode rhs = ast.rhs(pn);
    typeExprTop(rhs);
    ValueIndex value = getValue(rhs);

    TypeIndex type = (rhs != nullptr) ? ast.getInferredType(rhs) : TypeSystem::UNKNOWN;
    if(type == TypeSystem::VOID){
        error(ast.getSelection(rhs), "Cannot use void expression as a value");
        type = TypeSystem::UNKNOWN;
    }
    ParseNode lhs = ast.lhs(pn);
    if(lhs != nullptr){
        if(Symbol* sym = ast.getSym(lhs)){
            sym->type = type;
            sym->value = value;
        }
        ast.setInferredType(lhs, type);
    }
    ast.setInferredType(pn, type);
    if(value != ValueSystem::UNKNOWN){
        ParseNode value_pn = ast.getSimplification(rhs);
        if(lhs != nullptr) ast.setSimplification(lhs, value_pn);
        // ast.setSimplification(pn, value_pn);  // EVENTUALLY: this doesn't work with value simplification currently
    }
}

void Compiler::checkImportDependencyError(ParseNode pn) {
    if(module_resources == nullptr) return;
    ParseNode file_ref = ast.arg<0>(pn);
    if(file_ref == nullptr || ast.getOp(file_ref) != Code::OP_FILE_REF) return;
    const size_t dep_id = ast.getModuleId(file_ref);
    if(dep_id >= module_resources->size()) return;
    const ModuleSharedResources* dep_rsc = (*module_resources)[dep_id];
    if(dep_rsc == nullptr) return;

    std::string dep_err;
    if(dep_rsc->module != nullptr && !dep_rsc->module->getErrors().empty()){
        dep_err = std::string(dep_rsc->module->getErrors().front().getMessage());
    }else if(const ModuleError* me = dep_rsc->error_list.getHead()){
        dep_err = std::string(me->getError().getMessage());
    }
    if(dep_err.empty()) return;

    if(dep_err.rfind("Dependency error: ", 0) == 0){
        error(ast.getSelection(pn), dep_err);
    }else{
        std::string dep_name;
        if(dep_rsc->module != nullptr && !dep_rsc->module->source_file_document.path.empty()){
            const auto u8 = dep_rsc->module->source_file_document.path.filename().u8string();
            dep_name.assign(reinterpret_cast<const char*>(u8.data()), u8.size());
        }else{
            dep_name = ast.getSelection(file_ref).str();
        }
        error(ast.getSelection(pn), "Dependency error: " + dep_err + " in module dependency " + dep_name);
    }
}

void Compiler::typeImport(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IMPORT);
    checkImportDependencyError(pn);
}

void Compiler::typeFromImport(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_FROM_IMPORT);
    checkImportDependencyError(pn);

    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 1; i < nargs; i += 2){
        ParseNode var = ast.arg(pn, i);
        ParseNode alias = ast.arg(pn, i+1);
        ParseNode local_node = (alias != nullptr) ? alias : var;

        TypeIndex imported_type = TypeSystem::UNKNOWN;
        ValueIndex imported_val = ValueSystem::UNKNOWN;
        if(Symbol* sym = ast.getSym(local_node)){
            const Symbol* orig = sym->getOriginalSymbol();
            if(orig != sym) importSymbolTypeAndValue(orig, imported_type, imported_val);
            sym->type = imported_type;
            sym->value = imported_val;
        }

        ast.setInferredType(var, imported_type);
        if(alias != nullptr) ast.setInferredType(alias, imported_type);
        if(imported_val != ValueSystem::UNKNOWN){
            makeValue(var, imported_val);
            if(alias != nullptr) ast.setSimplification(alias, ast.getSimplification(var));
        }
    }
}

void Compiler::typeIfStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IF || ast.getOp(pn) == Code::OP_IF_ELSE);

    ParseNode condition = ast.arg<0>(pn);
    if(condition != nullptr){
        typeExpr(condition);
        TypeIndex condition_type = ast.getInferredType(condition);
        if(condition_type != TypeSystem::BOOLEAN && condition_type != TypeSystem::UNKNOWN){
            std::string error_msg = "IF statement requires Boolean condition, not type \"";
            ts.writeType(condition_type, error_msg);
            error_msg += '"';
            error(ast.getSelection(condition), error_msg);
        }
    }

    increaseLexicalDepth();
    ++control_flow_depth;
    typeStmt(ast.arg<1>(pn));
    --control_flow_depth;
    decreaseLexicalDepth();
}

void Compiler::typeIfElseStmt(ParseNode pn) {
    typeIfStmt(pn);
    increaseLexicalDepth();
    ++control_flow_depth;
    typeStmt(ast.arg<2>(pn));
    --control_flow_depth;
    decreaseLexicalDepth();
}

void Compiler::typeWhileStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_WHILE);

    ParseNode condition = ast.arg<0>(pn);
    if(condition != nullptr){
        typeExpr(condition);
        const TypeIndex condition_type = ast.getInferredType(condition);
        if(condition_type != TypeSystem::BOOLEAN && condition_type != TypeSystem::UNKNOWN){
            std::string error_msg = "WHILE statement requires Boolean condition, not type \"";
            ts.writeType(condition_type, error_msg);
            error_msg += '"';
            error(ast.getSelection(condition), error_msg);
        }
    }

    increaseLexicalDepth();
    ++control_flow_depth;
    typeStmt(ast.arg<1>(pn));
    --control_flow_depth;
    decreaseLexicalDepth();
}

void Compiler::typeForStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_FOR);

    increaseLexicalDepth();
    typeStmt(ast.arg<0>(pn));

    ParseNode condition = ast.arg<1>(pn);
    if(condition != nullptr){
        typeExpr(condition);
        const TypeIndex condition_type = ast.getInferredType(condition);
        if(condition_type != TypeSystem::BOOLEAN && condition_type != TypeSystem::UNKNOWN){
            std::string error_msg = "FOR statement requires Boolean condition, not type \"";
            ts.writeType(condition_type, error_msg);
            error_msg += '"';
            error(ast.getSelection(condition), error_msg);
        }
    }

    ++control_flow_depth;
    typeStmt(ast.arg<2>(pn));
    typeStmt(ast.arg<3>(pn));
    --control_flow_depth;
    decreaseLexicalDepth();
}

void Compiler::typeSwitchStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SWITCH);

    ParseNode key = ast.arg<0>(pn);
    TypeKindIndex key_kind = TKI_Unknown;
    if(key != nullptr){
        typeExpr(key);
        key_kind = ts.getTypeKindIndex(ast.getInferredType(key));
    }

    bool seen_default = false;
    std::vector<ValueIndex> seen_case_values;
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 1; i < nargs; i++){
        ParseNode clause = ast.arg(pn, i);
        if(clause == nullptr) continue;
        const Code::Op clause_op = ast.getOp(clause);
        increaseLexicalDepth();
        if(clause_op == Code::OP_CASE){
            ParseNode case_key = ast.lhs(clause);
            if(case_key != nullptr){
                typeExpr(case_key);
                const TypeIndex case_type = ast.getInferredType(case_key);
                const TypeKindIndex case_kind = ts.getTypeKindIndex(case_type);
                if(key_kind != TKI_Unknown && case_kind != TKI_Unknown && key_kind != case_kind){
                    std::string error_msg = "Switch case type \"";
                    ts.writeType(case_type, error_msg);
                    error_msg += "\" does not match switch key type";
                    error(ast.getSelection(case_key), error_msg);
                }
                const ValueIndex val = getValue(case_key);
                if(val != ValueSystem::UNKNOWN){
                    bool duplicate = false;
                    for(ValueIndex prev : seen_case_values){
                        if(vs.compareEquality(prev, val, true) == ValueSystem::TRUE){
                            duplicate = true;
                            break;
                        }
                    }
                    if(duplicate) error(ast.getSelection(case_key), "Duplicate case value in switch statement");
                    else seen_case_values.push_back(val);
                }
            }
        }else if(clause_op == Code::OP_DEFAULT){
            if(seen_default) error(ast.getSelection(ast.lhs(clause)), "Duplicate default case in switch statement");
            seen_default = true;
        }
        if(ParseNode body = ast.rhs(clause)){
            ++control_flow_depth;
            typeStmt(body);
            --control_flow_depth;
        }
        decreaseLexicalDepth();
    }
}

void Compiler::typeLetDeclaration(ParseNode pn) {
    ParseNode id = ast.arg<0>(pn);
    ParseNode type_node = ast.arg<1>(pn);
    ParseNode initialiser = ast.arg<2>(pn);

    TypeIndex type_index = TypeSystem::UNINITIALISED;
    if(type_node != nullptr){
        type_index = typeTypeSpec(type_node);
        if(initialiser != nullptr) typeCheck(initialiser, type_index);
    }else if(initialiser != nullptr){
        typeExprTop(initialiser);
        type_index = ast.getInferredType(initialiser);
        if(type_index == TypeSystem::VOID){
            error(ast.getSelection(initialiser), "Cannot use void expression as a value");
            type_index = TypeSystem::UNKNOWN;
        }
    }

    if(id != nullptr){
        if(Symbol* sym = ast.getSym(id)) sym->type = type_index;
        ast.setInferredType(id, type_index);
    }
    ast.setInferredType(pn, type_index);
    if(initialiser != nullptr) ast.setSimplification(pn, ast.getSimplification(initialiser));
}

void Compiler::typePrintStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_PRINT);
    ast.setIrrationalConversionOption(pn, rsc().settings.getIrrationalConversionOption());
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        ParseNode arg_node = ast.arg(pn, i);
        typeExprTop(arg_node);
        if(arg_node != nullptr && ast.getInferredType(arg_node) == TypeSystem::VOID)
            error(ast.getSelection(arg_node), "Cannot print void expression");
    }
}

void Compiler::typeReturnStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RETURN);

    ParseNode ret_expr = ast.child(pn);
    if(ret_expr == nullptr) return;
    typeExprTop(ret_expr);
    if(ast.getInferredType(ret_expr) == TypeSystem::VOID){
        error(ast.getSelection(ret_expr), "Cannot return void expression");
        return;
    }
    if(ret_type == TypeSystem::INVALID){
        ret_type = ast.getInferredType(ret_expr);
        if(current_fn_type != TypeSystem::INVALID && ts.getReturnType(current_fn_type) == TypeSystem::UNINITIALISED)
            ts.setReturnType(current_fn_type, ret_type);
    }else if(ret_type == TypeSystem::VOID){
        error(ast.getSelection(pn), "Cannot return value in void function");
        ret_type = TypeSystem::UNKNOWN;
    }else{
        ts.resetError();
        ret_type = ts.commonParent(ret_type, ast.getInferredType(ret_expr));
        if(ret_type != TypeSystem::ERROR){
            if(current_fn_type != TypeSystem::INVALID)
                ts.setReturnType(current_fn_type, ret_type);
            return;
        }
        error(ast.getSelection(pn), ts.errorMessage());
        ret_type = TypeSystem::UNKNOWN;
    }
}

void Compiler::typeReturnStmtEmpty(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RETURN_EMPTY);

    if(ret_type == TypeSystem::INVALID){
        ret_type = TypeSystem::VOID;
        if(current_fn_type != TypeSystem::INVALID && ts.getReturnType(current_fn_type) == TypeSystem::UNINITIALISED)
            ts.setReturnType(current_fn_type, ret_type);
    }else{
        ts.resetError();
        ret_type = ts.commonParent(ret_type, TypeSystem::VOID);
        if(ret_type != TypeSystem::ERROR) return;
        error(ast.getSelection(pn), ts.errorMessage());
    }
}

void Compiler::typeSettingsStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SETTINGS_UPDATE);

    ScopedSettings& s = rsc().settings;
    const auto settings_construct = rsc().getSettingsConstruct(pn);
    s.applyDiff(settings_construct->updates);
}

void Compiler::typeSymDeclaration(ParseNode pn) {
    ParseNode lhs = ast.lhs(pn);
    ParseNode rhs = ast.rhs(pn);

    TypeIndex type = (rhs != nullptr)
        ? ts.wrapSymbolic(typeTypeSpec(rhs))
        : TypeSystem::SYM_REAL;

    const std::string id = ast.getSelection(lhs).str();
    ValueIndex value = vs.createSymbol(id);

    if(Symbol* sym = ast.getSym(lhs)){
        sym->type = type;
        sym->value = value;
    }
    ast.setInferredType(lhs, type);

    makeValue(lhs, value);
}

void Compiler::typeExprTop(ParseNode pn) {
    if(pn == nullptr) return;
    const bool was_refinement_requested = request_refinement;
    request_refinement = false;

    typeExpr(pn);
    if(request_refinement) refine(pn, ValueSystem::AUTODIM, ValueSystem::AUTODIM);
    applyTopLevelIrrationalConversion(pn);

    request_refinement = was_refinement_requested;
}

void Compiler::applyTopLevelIrrationalConversion(ParseNode pn) {
    if(pn == nullptr) return;
    if(rsc().settings.getIrrationalConversionOption() != IrrationalConversionOption::CONVERT_TOP_EXPRESSION) return;

    const TypeIndex t = ast.getInferredType(pn);
    const bool is_non_sym_scalar = (ts.getTypeKindIndex(t) == TKI_Scalar && !ts.isSymbolic(t));
    const bool is_non_sym_matrix = (ts.isMatrix(t) && !ts.isSymbolic(ts.matEType(t)));
    if(!is_non_sym_scalar && !is_non_sym_matrix) return;

    ParseNode eff = ast.getSimplification(pn);
    if(eff == nullptr) eff = pn;
    if(ast.getOp(eff) != Code::OP_VALUE) return;

    const ValueIndex orig = ast.getValueIndex(eff);
    const ValueIndex approx = vs.convertIrrationalToFloat(orig);
    if(approx == orig) return;

    if(vs.isNan(approx)){
        error(ast.getSelection(pn), "Math domain error");
    }else{
        if(is_non_sym_scalar) ast.setInferredType(pn, TypeSystem::FLOAT);
        else ast.setInferredType(pn, ts.matrix(TypeSystem::FLOAT, ts.matRows(t), ts.matCols(t)));
        makeValue(pn, approx);
    }
}

void Compiler::typeExpr(ParseNode pn) {
    if(pn == nullptr) return;

    switch (ast.getOp(pn)) {
        case Code::OP_ABS: typeUnaryMath(pn); break;
        case Code::OP_ACCENT_HAT: typeHat(pn); break;
        case Code::OP_ACCESSED_VAR: typeIdentifier(pn); break;
        case Code::OP_ADDITION: typeAddition(pn); break;
        case Code::OP_AMBIGUOUS_PARENTHETICAL: typeAmbiguousParenthetical(pn); break;
        case Code::OP_APPROX: typeApprox<true>(pn); break;
        case Code::OP_ARCCOSECANT: typeUnaryMath(pn); break;
        case Code::OP_ARCCOSINE: typeUnaryMath(pn); break;
        case Code::OP_ARCCOTANGENT: typeUnaryMath(pn); break;
        case Code::OP_ARCSECANT: typeUnaryMath(pn); break;
        case Code::OP_ARCSINE: typeUnaryMath(pn); break;
        case Code::OP_ARCTANGENT: typeUnaryMath(pn); break;
        case Code::OP_BIJECTIVE_MAPPING: typeVee(pn); break;
        case Code::OP_BINOMIAL: typeBinaryMath(pn); break;
        case Code::OP_CALL: typeCall(pn); break;
        case Code::OP_CASES: typeCases(pn); break;
        case Code::OP_CEIL: typeUnaryMath(pn); break;
        case Code::OP_COLS: typeMatrixDimQuery(pn); break;
        case Code::OP_COMP_ERR_FUNC: typeUnaryMath(pn); break;
        case Code::OP_COSECANT: typeUnaryMath(pn); break;
        case Code::OP_COSINE: typeUnaryMath(pn); break;
        case Code::OP_COTANGENT: typeUnaryMath(pn); break;
        case Code::OP_CROSS: typeCross(pn); break;
        case Code::OP_DECIMAL_LITERAL: typeDecimal(pn); break;
        case Code::OP_DEFINITE_INTEGRAL: typeDefiniteIntegral(pn); break;
        case Code::OP_DERIVATIVE: typeDerivative(pn); break;
        case Code::OP_DIVIDE: typeDivision(pn); break;
        case Code::OP_DOT: typeDot(pn); break;
        case Code::OP_EQUAL_TO: typeEquality<true>(pn); break;
        case Code::OP_ERROR: break;
        case Code::OP_ERROR_FUNCTION: typeUnaryMath(pn); break;
        case Code::OP_EULERS_NUMBER: typeIrrationalValue<Code::OP_EULERS_NUMBER>(pn, M_E); break;
        case Code::OP_EXP: typeUnaryMath(pn); break;
        case Code::OP_FACTORIAL: typeUnaryMath(pn); break;
        case Code::OP_FALSE: ast.setInferredType(pn, TypeSystem::BOOLEAN); makeValue(pn, ValueSystem::FALSE); break;
        case Code::OP_FLOOR: typeUnaryMath(pn); break;
        case Code::OP_FORWARDSLASH: typeDivision(pn); break;
        case Code::OP_FRACTION: typeDivision(pn); break;
        case Code::OP_GREATER: typeOrdering<true>(pn); break;
        case Code::OP_GROUP_BRACKET: typeGroup(pn); break;
        case Code::OP_GROUP_PAREN: typeGroup(pn); break;
        case Code::OP_HYPERBOLIC_ARCCOSECANT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCCOSINE: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCSECANT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCSINE: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCTANGENT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COSECANT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COSINE: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COTANGENT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_SECANT: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_SINE: typeUnaryMath(pn); break;
        case Code::OP_HYPERBOLIC_TANGENT: typeUnaryMath(pn); break;
        case Code::OP_IDENTIFIER: typeIdentifier(pn); break;
        case Code::OP_IDENTITY_AUTOSIZE: typeIdentity(pn); break;
        case Code::OP_IDENTITY_MATRIX: typeSizedMatrix(pn); break;
        case Code::OP_IMAGINARY: typeImaginary(pn); break;
        case Code::OP_IMPLICIT_MULTIPLY: typeMultiplication(pn); break;
        case Code::OP_INTEGER_LITERAL: typeInt(pn); break;
        case Code::OP_INTEGER_SCIENTIFIC_LITERAL: typeIntegerScientificLiteral(pn); break;
        case Code::OP_LAMBDA: typeAlgorithmStmt(pn); break;
        case Code::OP_LENGTH: typeMatrixDimQuery(pn); break;
        case Code::OP_LESS: typeOrdering<false>(pn); break;
        case Code::OP_LIMIT: error(ast.getSelection(pn), "Limits are not yet implemented"); break;
        case Code::OP_LOGARITHM: typeUnaryMath(pn); break;
        case Code::OP_LOGARITHM_BASE: typeBinaryMath(pn); break;
        case Code::OP_LOGICAL_AND: typeLogicalNary<true>(pn); break;
        case Code::OP_LOGICAL_NOT: typeLogicalNot(pn); break;
        case Code::OP_LOGICAL_OR: typeLogicalNary<false>(pn); break;
        case Code::OP_MATRIX: typeMatrix(pn); break;
        case Code::OP_MODULUS: typeBinaryMath(pn); break;
        case Code::OP_MULTIPLICATION: typeMultiplication(pn); break;
        case Code::OP_NATURAL_LOG: typeUnaryMath(pn); break;
        case Code::OP_NORM: typeNorm(pn); break;
        case Code::OP_NORM_1: typeNorm(pn); break;
        case Code::OP_NORM_INFTY: typeNorm(pn); break;
        case Code::OP_NORM_p: typeNorm(pn); break;
        case Code::OP_NOT_APPROX: typeApprox<false>(pn); break;
        case Code::OP_NOT_EQUAL: typeEquality<false>(pn); break;
        case Code::OP_ONES_MATRIX: typeSizedMatrix(pn); break;
        case Code::OP_PARTIAL: typeDerivative(pn); break;
        case Code::OP_PI: typeIrrationalValue<Code::OP_PI>(pn, M_PI); break;
        case Code::OP_POWER: typeBinaryMath(pn); break;
        case Code::OP_PRODUCT: typeBigOp<false>(pn); break;
        case Code::OP_PSEUDO_INVERSE: typePseudoInverse(pn); break;
        case Code::OP_RATIONAL_SCIENTIFIC_LITERAL: typeRationalScientificLiteral(pn); break;
        case Code::OP_ROOT: typeBinaryMath(pn); break;
        case Code::OP_ROWS: typeMatrixDimQuery(pn); break;
        case Code::OP_SCOPE_ACCESS: typeAccess(pn); break;
        case Code::OP_SECANT: typeUnaryMath(pn); break;
        case Code::OP_SIGN_FUNCTION: typeUnaryMath(pn); break;
        case Code::OP_SINE: typeUnaryMath(pn); break;
        case Code::OP_SINGLE_CHAR_MULT_PROXY: typeSingleCharMultProxy(pn); break;
        case Code::OP_SLICE: typeSlice(pn); break;
        case Code::OP_SLICE_ALL: ast.setInferredType(pn, TypeSystem::INT); break;
        case Code::OP_SQRT: typeUnaryMath(pn); break;
        case Code::OP_STRING: typeString(pn); break;
        case Code::OP_SUBSCRIPT_ACCESS: typeSubscriptAccess(pn); break;
        case Code::OP_SUBTRACTION: typeSubtraction(pn); break;
        case Code::OP_SUMMATION: typeBigOp<true>(pn); break;
        case Code::OP_SYMBOLIC_VAR: typeSymImplicitDeclaration(pn); break;
        case Code::OP_TANGENT: typeUnaryMath(pn); break;
        case Code::OP_TRANSPOSE: typeTranspose(pn); break;
        case Code::OP_TRUE: ast.setInferredType(pn, TypeSystem::BOOLEAN); makeValue(pn, ValueSystem::TRUE); break;
        case Code::OP_UNARY_MINUS: typeUnaryMinus(pn); break;
        case Code::OP_UNIT_VECTOR: typeUnitVectorExplicit(pn); break;
        case Code::OP_UNIT_VECTOR_AUTOSIZE: typeUnitVector(pn); break;
        case Code::OP_VALUE:
            assert(ast.getValueIndex(pn) != ValueSystem::UNKNOWN);
            assert(ts.getTypeKindIndex(ast.getInferredType(pn)) != TKI_Unknown);
            break;
        case Code::OP_ZERO_MATRIX: typeSizedMatrix(pn); break;
        default: error(ast.getSelection(pn),
                  "type checking not implemented for this expr " + std::to_string(ast.getOp(pn)));
            // EVENTUALLY: this should use lifted source for selection
    }
}

void Compiler::typeGroup(ParseNode pn) {
    ParseNode inner = ast.child(pn);
    if(inner == nullptr) return;
    typeExpr(inner);
    ast.setInferredType(pn, ast.getInferredType(inner));
    ParseNode simp = ast.getSimplification(inner);
    ast.setSimplification(pn, simp != nullptr ? simp : inner);
}

void Compiler::typeAddition(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ADDITION);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    const size_t nargs = ast.getNumArgs(pn);
    bool had_error = false;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        if(child_node == nullptr){ had_error = true; continue; }
        typeExpr(child_node);
        if(ts.supportsAddOperator(ast.getInferredType(child_node))) continue;
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(ast.getInferredType(child_node), err_msg);
        err_msg += "\" does not support '+'";
        error(ast.getSelection(child_node), err_msg);
    }
    if(had_error) return;

    assert(nargs >= 2);
    TypeIndex inferred_type = ast.getInferredType(ast.arg<0>(pn));
    for(size_t i = 1; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        TypeIndex child_type = ast.getInferredType(child_node);
        ts.resetError();
        TypeIndex result_type = ts.addResultType(inferred_type, child_type);
        if(result_type == TypeSystem::ERROR){
            const Typeset::Selection span(
                ast.getSelection(ast.arg(pn, i - 1)).left,
                ast.getSelection(child_node).right);
            error(span, ts.errorMessage());
            return;
        }
        inferred_type = result_type;
    }

    ast.setInferredType(pn, inferred_type);

    const TypeKindIndex result_kind = ts.getTypeKindIndex(inferred_type);
    if(result_kind == TKI_Scalar){
        for(size_t i = 0; i < nargs; i++){
            ParseNode child_node = ast.arg(pn, i);
            if(ts.is1x1Matrix(ast.getInferredType(child_node)) && !checkScalarFrom1x1Matrix(child_node))
                return;
        }
        // All operands are known scalars (never UNKNOWN or TKM_Object):
        // flatten nested scalar '+' and fold all compile-time OP_VALUE operands
        // (concrete numbers and symbolic values) via KiCAS2, while keeping runtime
        // operands separate (e.g. 1 + 1 + x + x -> 2 + x + x for runtime x,
        // vs 2 + 2x as a single OP_VALUE when x is a symbolic value).
        const size_t val_start = expr_val_scratch.size();
        ast.prepareNary();
        size_t runtime_count = 0;
        bool flattened = false;

        auto collect = [&](auto&& self, ParseNode node) -> void {
            ParseNode eff = ast.getSimplification(node);
            if(eff == nullptr) eff = node;
            if(ast.getOp(eff) == Code::OP_VALUE){
                ValueIndex v = ast.getValueIndex(eff);
                if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
                    v = vs.readMatrix(v).elems[0];
                expr_val_scratch.push_back(v);
            }else if(ast.getOp(eff) == Code::OP_ADDITION
                     && ts.getTypeKindIndex(ast.getInferredType(eff)) == TKI_Scalar){
                flattened = true;
                const size_t n = ast.getNumArgs(eff);
                for(size_t i = 0; i < n; i++) self(self, ast.arg(eff, i));
            }else{
                ast.addNaryChild(eff);
                ++runtime_count;
            }
        };
        for(size_t i = 0; i < nargs; i++) collect(collect, ast.arg(pn, i));

        const std::span<const ValueIndex> const_vals(
            expr_val_scratch.data() + val_start,
            expr_val_scratch.size() - val_start);

        if(runtime_count == 0){
            ast.cancelNary();
            ValueIndex folded = vs.addScalars(const_vals, rat_opt);
            makeValue(pn, folded);
        }else{
            ValueIndex folded_const = ValueSystem::UNKNOWN;
            bool drop_const = false;
            if(!const_vals.empty()){
                folded_const = (const_vals.size() == 1)
                    ? const_vals[0]
                    : vs.addScalars(const_vals, rat_opt);
                drop_const = vs.isZero(folded_const);
            }

            if(runtime_count == 1 && (const_vals.empty() || drop_const)){
                ParseNode sole_runtime = ast.popNaryChild();
                ast.cancelNary();
                ast.setSimplification(pn, sole_runtime);
            }else if(flattened || const_vals.size() >= 2 || drop_const){
                if(!const_vals.empty() && !drop_const){
                    ParseNode val_node = ast.addTerminal(Code::OP_VALUE, ast.getSelection(pn));
                    ast.setValueIndex(val_node, folded_const);
                    ast.setInferredType(val_node, inferred_type);
                    ast.addNaryChild(val_node);
                }
                ParseNode simplified = ast.finishNary(Code::OP_ADDITION, ast.getSelection(pn));
                ast.setInferredType(simplified, inferred_type);
                ast.setRationalConversionOption(simplified, rat_opt);
                ast.setSimplification(pn, simplified);
            }else{
                ast.cancelNary();
            }
        }
        expr_val_scratch.resize(val_start);
    }else if(result_kind == TKI_String){
        // Known strings: associative (flatten & fold adjacent constants), NOT commutative.
        const size_t val_start = expr_val_scratch.size();
        ast.prepareNary();
        size_t reduced_count = 0;
        bool flattened = false;
        bool folded_any = false;
        ParseNode pending_str_node = nullptr;

        auto flush_run = [&]() {
            if(pending_str_node == nullptr) return;
            const size_t run_len = expr_val_scratch.size() - val_start;
            if(run_len == 0){
                ast.addNaryChild(pending_str_node);
            }else{
                folded_any = true;
                const std::span<const ValueIndex> run(expr_val_scratch.data() + val_start, run_len);
                ValueIndex merged = vs.concatStrings(run);
                ParseNode val_node = ast.addTerminal(Code::OP_VALUE, ast.getSelection(pn));
                ast.setValueIndex(val_node, merged);
                ast.setInferredType(val_node, TypeSystem::STRING);
                ast.addNaryChild(val_node);
                expr_val_scratch.resize(val_start);
            }
            pending_str_node = nullptr;
            ++reduced_count;
        };

        auto collect = [&](auto&& self, ParseNode node) -> void {
            ParseNode eff = ast.getSimplification(node);
            if(eff == nullptr) eff = node;
            if(ast.getOp(eff) == Code::OP_ADDITION
               && ts.getTypeKindIndex(ast.getInferredType(eff)) == TKI_String){
                flattened = true;
                const size_t n = ast.getNumArgs(eff);
                for(size_t i = 0; i < n; i++) self(self, ast.arg(eff, i));
            }else if(ast.getOp(eff) == Code::OP_VALUE){
                if(pending_str_node == nullptr){
                    pending_str_node = eff;
                }else{
                    if(expr_val_scratch.size() == val_start)
                        expr_val_scratch.push_back(ast.getValueIndex(pending_str_node));
                    expr_val_scratch.push_back(ast.getValueIndex(eff));
                }
            }else{
                flush_run();
                ast.addNaryChild(eff);
                ++reduced_count;
            }
        };
        for(size_t i = 0; i < nargs; i++) collect(collect, ast.arg(pn, i));
        flush_run();

        if(reduced_count == 1){
            ParseNode sole = ast.popNaryChild();
            ast.cancelNary();
            ast.setSimplification(pn, sole);
        }else if(flattened || folded_any){
            ParseNode simplified = ast.finishNary(Code::OP_ADDITION, ast.getSelection(pn));
            ast.setInferredType(simplified, TypeSystem::STRING);
            ast.setRationalConversionOption(simplified, rat_opt);
            ast.setSimplification(pn, simplified);
        }else{
            ast.cancelNary();
        }
        expr_val_scratch.resize(val_start);
    }else if(ts.isMatrix(inferred_type)){
        ValueIndex acc = getValue(ast.arg<0>(pn));
        if(acc != ValueSystem::UNKNOWN){
            for(size_t i = 1; i < nargs; i++){
                ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN){ acc = ValueSystem::UNKNOWN; break; }
                acc = vs.addMatrix(acc, v, rat_opt);
                if(acc == ValueSystem::UNKNOWN) break;
            }
            if(acc != ValueSystem::UNKNOWN) makeValue(pn, acc);
        }
    }
    // UNKNOWN or TKM_Object: leave unfolded/unflattened to preserve operator-overload semantics.
}

void Compiler::typeUnaryMinus(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNARY_MINUS);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    ParseNode child_node = ast.child(pn);
    if(child_node == nullptr) return;
    typeExpr(child_node);
    const TypeIndex child_type = ast.getInferredType(child_node);
    if(!ts.supportsNumericOperator(child_type)){
        std::string err_msg = "Type \"";
        ts.writeType(child_type, err_msg);
        err_msg += "\" does not support unary '-'";
        error(ast.getSelection(child_node), err_msg);
        return;
    }

    ast.setInferredType(pn, child_type);

    if(ts.getTypeKindIndex(child_type) == TKI_Scalar){
        ParseNode eff = ast.getSimplification(child_node);
        if(eff == nullptr) eff = child_node;
        if(ast.getOp(eff) == Code::OP_VALUE){
            makeValue(pn, vs.negScalar(ast.getValueIndex(eff), rat_opt));
        }else if(ast.getOp(eff) == Code::OP_UNARY_MINUS
                 && ts.getTypeKindIndex(ast.getInferredType(eff)) == TKI_Scalar){
            ParseNode inner = ast.child(eff);
            ParseNode inner_eff = ast.getSimplification(inner);
            ast.setSimplification(pn, inner_eff != nullptr ? inner_eff : inner);
        }
    }else if(ts.isMatrix(child_type)){
        const ValueIndex v = getValue(child_node);
        if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix)
            makeValue(pn, vs.negMatrix(v, rat_opt));
    }
}

void Compiler::typeSubtraction(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SUBTRACTION);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    ParseNode lhs_node = ast.lhs(pn);
    ParseNode rhs_node = ast.rhs(pn);
    if(lhs_node == nullptr || rhs_node == nullptr) return;
    typeExpr(lhs_node);
    typeExpr(rhs_node);

    const TypeIndex lhs_type = ast.getInferredType(lhs_node);
    const TypeIndex rhs_type = ast.getInferredType(rhs_node);
    bool had_error = false;
    if(!ts.supportsNumericOperator(lhs_type)){
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(lhs_type, err_msg);
        err_msg += "\" does not support '-'";
        error(ast.getSelection(lhs_node), err_msg);
    }
    if(!ts.supportsNumericOperator(rhs_type)){
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(rhs_type, err_msg);
        err_msg += "\" does not support '-'";
        error(ast.getSelection(rhs_node), err_msg);
    }
    if(had_error) return;

    ts.resetError();
    const TypeIndex result_type = ts.subResultType(lhs_type, rhs_type);
    if(result_type == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        return;
    }

    ast.setInferredType(pn, result_type);

    if(ts.getTypeKindIndex(result_type) == TKI_Scalar){
        if(ts.is1x1Matrix(lhs_type) && !checkScalarFrom1x1Matrix(lhs_node)) return;
        if(ts.is1x1Matrix(rhs_type) && !checkScalarFrom1x1Matrix(rhs_node)) return;

        ParseNode lhs_eff = ast.getSimplification(lhs_node);
        if(lhs_eff == nullptr) lhs_eff = lhs_node;
        ParseNode rhs_eff = ast.getSimplification(rhs_node);
        if(rhs_eff == nullptr) rhs_eff = rhs_node;

        const bool lhs_val = (ast.getOp(lhs_eff) == Code::OP_VALUE);
        const bool rhs_val = (ast.getOp(rhs_eff) == Code::OP_VALUE);
        auto unwrap1x1 = [&](ValueIndex v) noexcept {
            if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
                return vs.readMatrix(v).elems[0];
            return v;
        };
        if(lhs_val && rhs_val){
            makeValue(pn, vs.subScalar(unwrap1x1(ast.getValueIndex(lhs_eff)), unwrap1x1(ast.getValueIndex(rhs_eff)), rat_opt));
        }else if(rhs_val && vs.isZero(unwrap1x1(ast.getValueIndex(rhs_eff)))){
            ast.setSimplification(pn, lhs_eff);
        }else if(lhs_val && vs.isZero(unwrap1x1(ast.getValueIndex(lhs_eff)))){
            ParseNode neg_node = ast.addUnary(Code::OP_UNARY_MINUS, ast.getSelection(pn), rhs_eff);
            ast.setInferredType(neg_node, result_type);
            ast.setRationalConversionOption(neg_node, rat_opt);
            ast.setSimplification(pn, neg_node);
        }
    }else if(ts.isMatrix(result_type)){
        const ValueIndex lv = getValue(lhs_node);
        const ValueIndex rv = getValue(rhs_node);
        if(lv != ValueSystem::UNKNOWN && rv != ValueSystem::UNKNOWN){
            const ValueIndex folded = vs.subMatrix(lv, rv, rat_opt);
            if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
        }
    }
}

void Compiler::typeCross(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CROSS);
    const size_t nargs = ast.getNumArgs(pn);
    bool has_matrix = false;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child = ast.arg(pn, i);
        if(child == nullptr) continue;
        typeExpr(child);
        if(ts.isMatrix(ast.getInferredType(child))) has_matrix = true;
    }
    if(!has_matrix){
        typeMultiplication(pn);
        return;
    }

    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    assert(nargs >= 2);
    ts.resetError();
    TypeIndex inferred = ast.getInferredType(ast.arg<0>(pn));
    for(size_t i = 1; i < nargs; i++){
        ParseNode child = ast.arg(pn, i);
        TypeIndex res = ts.crossResultType(inferred, ast.getInferredType(child));
        if(res == TypeSystem::ERROR){
            error(ast.getSelection(pn), ts.errorMessage());
            return;
        }
        inferred = res;
    }
    ast.setInferredType(pn, inferred);

    ValueIndex acc = getValue(ast.arg<0>(pn));
    if(acc != ValueSystem::UNKNOWN){
        for(size_t i = 1; i < nargs; i++){
            ValueIndex v = getValue(ast.arg(pn, i));
            if(v == ValueSystem::UNKNOWN){ acc = ValueSystem::UNKNOWN; break; }
            acc = vs.crossMatrix(acc, v, rat_opt);
            if(acc == ValueSystem::UNKNOWN) break;
        }
        if(acc != ValueSystem::UNKNOWN) makeValue(pn, acc);
    }
}

void Compiler::typeDot(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DOT);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    const size_t nargs = ast.getNumArgs(pn);
    bool had_error = false;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child = ast.arg(pn, i);
        if(child == nullptr){ had_error = true; continue; }
        typeExpr(child);
    }
    if(had_error || nargs < 2) return;

    ts.resetError();
    TypeIndex inferred = ast.getInferredType(ast.arg<0>(pn));
    for(size_t i = 1; i < nargs; i++){
        ParseNode child = ast.arg(pn, i);
        TypeIndex res = ts.dotResultType(inferred, ast.getInferredType(child));
        if(res == TypeSystem::ERROR){
            error(ast.getSelection(pn), ts.errorMessage());
            return;
        }
        inferred = res;
    }
    ast.setInferredType(pn, inferred);

    ValueIndex acc = getValue(ast.arg<0>(pn));
    if(acc != ValueSystem::UNKNOWN){
        for(size_t i = 1; i < nargs; i++){
            ValueIndex v = getValue(ast.arg(pn, i));
            if(v == ValueSystem::UNKNOWN){ acc = ValueSystem::UNKNOWN; break; }
            if(vs.getType(acc) == VT_Matrix && vs.getType(v) == VT_Matrix)
                acc = vs.dotMatrix(acc, v, rat_opt);
            else if(vs.getType(acc) == VT_CasNode && vs.getType(v) == VT_CasNode)
                acc = vs.mulScalar(acc, v, rat_opt);
            else
                acc = ValueSystem::UNKNOWN;
            if(acc == ValueSystem::UNKNOWN) break;
        }
        if(acc != ValueSystem::UNKNOWN) makeValue(pn, acc);
    }
}

void Compiler::typeTranspose(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_TRANSPOSE);
    if(ast.getNumArgs(pn) == 0){
        error(ast.getSelection(pn), "Transpose symbol 'T' can only be used as an exponent");
        return;
    }
    ParseNode child = ast.child(pn);
    if(child == nullptr) return;
    typeExpr(child);

    ts.resetError();
    const TypeIndex res = ts.transposeResultType(ast.getInferredType(child));
    if(res == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        return;
    }
    ast.setInferredType(pn, res);

    const ValueIndex v = getValue(child);
    if(v != ValueSystem::UNKNOWN){
        if(vs.getType(v) == VT_Matrix) makeValue(pn, vs.transposeMatrix(v));
        else if(vs.getType(v) == VT_CasNode) makeValue(pn, v);
    }
}

void Compiler::typePseudoInverse(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_PSEUDO_INVERSE);
    ParseNode child = ast.child(pn);
    if(child == nullptr) return;
    typeExpr(child);

    ts.resetError();
    const TypeIndex res = ts.pseudoInverseResultType(ast.getInferredType(child));
    if(res == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        return;
    }
    ast.setInferredType(pn, res);

    const ValueIndex v = getValue(child);
    if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix){
        const ValueIndex folded = vs.pseudoInverseMatrix(v);
        if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
    }
}

void Compiler::typeMatrixDimQuery(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_ROWS || op == Code::OP_COLS || op == Code::OP_LENGTH);
    ParseNode child = ast.child(pn);
    if(child == nullptr) return;
    typeExpr(child);

    const TypeIndex child_type = ast.getInferredType(child);
    ast.setInferredType(pn, TypeSystem::INT);

    if(ts.isMatrix(child_type)){
        const ValueIndex r = ts.matRows(child_type);
        const ValueIndex c = ts.matCols(child_type);
        if(op == Code::OP_ROWS){
            if(vs.getType(r) == VT_CasNode) makeValue(pn, r);
        }else if(op == Code::OP_COLS){
            if(vs.getType(c) == VT_CasNode) makeValue(pn, c);
        }else{
            int64_t ri = 0, ci = 0;
            if(vs.extractInt64(r, ri) && vs.extractInt64(c, ci)){
                if(ri > 1 && ci > 1){
                    error(ast.getSelection(pn), "Length is only defined for vectors, not matrices");
                    return;
                }
                makeValue(pn, vs.createInt64(std::max(ri, ci)));
            }
        }
    }else if(op == Code::OP_LENGTH && ts.getTypeKindIndex(child_type) == TKI_String){
        const ValueIndex v = getValue(child);
        if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_String)
            makeValue(pn, vs.createInt64(static_cast<int64_t>(vs.readString(v).size())));
    }else if(ts.getTypeKindIndex(child_type) == TKI_Scalar){
        makeValue(pn, ValueSystem::ONE);
    }else if(ts.getTypeKindIndex(child_type) != TKI_Unknown && child_type != TypeSystem::INVALID){
        std::string err_msg = "Expected matrix operand, found type \"";
        ts.writeType(child_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(child), err_msg);
    }
}

void Compiler::typeSizedMatrix(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_IDENTITY_MATRIX || op == Code::OP_ZERO_MATRIX || op == Code::OP_ONES_MATRIX);
    ParseNode rows_pn = ast.lhs(pn);
    ParseNode cols_pn = ast.rhs(pn);
    if(rows_pn == nullptr || cols_pn == nullptr) return;
    typeExpr(rows_pn);
    typeExpr(cols_pn);

    auto checkDimInt = [&](ParseNode dim_pn) -> bool {
        const TypeIndex t = ast.getInferredType(dim_pn);
        if(ts.getTypeKindIndex(t) == TKI_Unknown || t == TypeSystem::INVALID) return true;
        if(!ts.isInteger(t)){
            std::string err_msg = "Matrix dimension must be an integer, found type \"";
            ts.writeType(t, err_msg);
            err_msg += '"';
            error(ast.getSelection(dim_pn), err_msg);
            return false;
        }
        return true;
    };
    if(!checkDimInt(rows_pn) || !checkDimInt(cols_pn)) return;

    const ValueIndex r_val = getValue(rows_pn);
    const ValueIndex c_val = getValue(cols_pn);
    ast.setInferredType(pn, ts.matrix(TypeSystem::INT, r_val, c_val));

    int64_t r = 0, c = 0;
    if(vs.extractInt64(r_val, r) && vs.extractInt64(c_val, c)){
        if(r < 1 || c < 1){
            error(ast.getSelection(pn), "Matrix dimension must be at least 1");
            return;
        }
        const size_t ur = static_cast<size_t>(r);
        const size_t uc = static_cast<size_t>(c);
        ValueIndex folded = ValueSystem::UNKNOWN;
        if(op == Code::OP_IDENTITY_MATRIX) folded = vs.createIdentityMatrix(ur, uc);
        else if(op == Code::OP_ZERO_MATRIX) folded = vs.createZeroMatrix(ur, uc);
        else folded = vs.createMatrix(ur, uc, std::vector<ValueIndex>(ur * uc, ValueSystem::ONE));
        makeValue(pn, folded);
    }
}

template<bool IsApprox>
void Compiler::typeApprox(ParseNode pn) {
    assert(ast.getOp(pn) == (IsApprox ? Code::OP_APPROX : Code::OP_NOT_APPROX));
    ParseNode lhs_node = ast.lhs(pn);
    ParseNode rhs_node = ast.rhs(pn);
    if(lhs_node == nullptr || rhs_node == nullptr) return;
    typeExpr(lhs_node);
    typeExpr(rhs_node);

    const TypeIndex lhs_type = ast.getInferredType(lhs_node);
    const TypeIndex rhs_type = ast.getInferredType(rhs_node);
    if(lhs_type == TypeSystem::INVALID || rhs_type == TypeSystem::INVALID) return;

    auto isApproxComparable = [&](TypeIndex t) noexcept {
        const TypeKindIndex k = ts.getTypeKindIndex(t);
        return k == TKI_Scalar || k == TKI_Unknown || ts.isMatrix(t);
    };
    if(!isApproxComparable(lhs_type) || !isApproxComparable(rhs_type)){
        std::string err_msg = "Cannot approximately compare types \"";
        ts.writeType(lhs_type, err_msg);
        err_msg += "\" and \"";
        ts.writeType(rhs_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(pn), err_msg);
        return;
    }

    ast.setInferredType(pn, TypeSystem::BOOLEAN);
    const ValueIndex lv = getValue(lhs_node);
    const ValueIndex rv = getValue(rhs_node);
    if(lv != ValueSystem::UNKNOWN && rv != ValueSystem::UNKNOWN){
        const ValueIndex res = vs.compareApprox(lv, rv, IsApprox);
        if(res != ValueSystem::UNKNOWN) makeValue(pn, res);
    }
}

void Compiler::typeMultiplication(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_MULTIPLICATION ||
           ast.getOp(pn) == Code::OP_IMPLICIT_MULTIPLY ||
           ast.getOp(pn) == Code::OP_CROSS);
    const size_t nargs = ast.getNumArgs(pn);

    size_t start_idx = 0;
    if(ast.getOp(pn) == Code::OP_IMPLICIT_MULTIPLY && nargs == 2){
        ParseNode lhs = ast.arg<0>(pn);
        if(lhs != nullptr){
            typeExpr(lhs);
            start_idx = 1;
            const TypeIndex lhs_type = ast.getInferredType(lhs);
            const TypeKindIndex lhs_kind = ts.getTypeKindIndex(lhs_type);
            if(lhs_kind == TKI_Function || lhs_kind == TKI_FunctionSet){
                ast.setOp(pn, Code::OP_CALL);
                ast.setNumPositionalArgs(pn, 1);
                if(lhs_kind == TKI_Function) typeFunctionCall(pn, lhs_type);
                else typeFunctionSetCall(pn, lhs_type);
                return;
            }
        }
    }

    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    bool had_error = false;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        if(child_node == nullptr){ had_error = true; continue; }
        if(i >= start_idx) typeExpr(child_node);
        if(ts.supportsNumericOperator(ast.getInferredType(child_node))) continue;
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(ast.getInferredType(child_node), err_msg);
        err_msg += "\" does not support '*'";
        error(ast.getSelection(child_node), err_msg);
    }
    if(had_error) return;

    assert(nargs >= 2);
    ts.resetError();
    TypeIndex inferred_type = ast.getInferredType(ast.arg<0>(pn));
    for(size_t i = 1; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        TypeIndex result_type = ts.mulResultType(inferred_type, ast.getInferredType(child_node));
        if(result_type == TypeSystem::ERROR){
            const Typeset::Selection span(
                ast.getSelection(ast.arg(pn, i - 1)).left,
                ast.getSelection(child_node).right);
            error(span, ts.errorMessage());
            return;
        }
        inferred_type = result_type;
    }

    ast.setInferredType(pn, inferred_type);

    if(ts.getTypeKindIndex(inferred_type) == TKI_Scalar){
        for(size_t i = 0; i < nargs; i++){
            ParseNode child_node = ast.arg(pn, i);
            if(ts.is1x1Matrix(ast.getInferredType(child_node)) && !checkScalarFrom1x1Matrix(child_node))
                return;
        }
        const size_t val_start = expr_val_scratch.size();
        ast.prepareNary();
        size_t runtime_count = 0;
        bool flattened = false;

        auto collect = [&](auto&& self, ParseNode node) -> void {
            ParseNode eff = ast.getSimplification(node);
            if(eff == nullptr) eff = node;
            const Code::Op eff_op = ast.getOp(eff);
            if(eff_op == Code::OP_VALUE){
                ValueIndex v = ast.getValueIndex(eff);
                if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
                    v = vs.readMatrix(v).elems[0];
                expr_val_scratch.push_back(v);
            }else if((eff_op == Code::OP_MULTIPLICATION || eff_op == Code::OP_IMPLICIT_MULTIPLY)
                     && ts.getTypeKindIndex(ast.getInferredType(eff)) == TKI_Scalar){
                flattened = true;
                const size_t n = ast.getNumArgs(eff);
                for(size_t i = 0; i < n; i++) self(self, ast.arg(eff, i));
            }else{
                ast.addNaryChild(eff);
                ++runtime_count;
            }
        };
        for(size_t i = 0; i < nargs; i++) collect(collect, ast.arg(pn, i));

        const std::span<const ValueIndex> const_vals(
            expr_val_scratch.data() + val_start,
            expr_val_scratch.size() - val_start);

        if(runtime_count == 0){
            ast.cancelNary();
            ValueIndex folded = vs.mulScalars(const_vals, rat_opt);
            makeValue(pn, folded);
        }else{
            ValueIndex folded_const = ValueSystem::UNKNOWN;
            bool drop_const = false;
            if(!const_vals.empty()){
                folded_const = (const_vals.size() == 1)
                    ? const_vals[0]
                    : vs.mulScalars(const_vals, rat_opt);
                drop_const = vs.isOne(folded_const);
            }

            if(runtime_count == 1 && (const_vals.empty() || drop_const)){
                ParseNode sole_runtime = ast.popNaryChild();
                ast.cancelNary();
                ast.setSimplification(pn, sole_runtime);
            }else if(flattened || const_vals.size() >= 2 || drop_const){
                if(!const_vals.empty() && !drop_const){
                    ParseNode val_node = ast.addTerminal(Code::OP_VALUE, ast.getSelection(pn));
                    ast.setValueIndex(val_node, folded_const);
                    ast.setInferredType(val_node, inferred_type);
                    ast.addNaryChild(val_node);
                }
                ParseNode simplified = ast.finishNary(Code::OP_MULTIPLICATION, ast.getSelection(pn));
                ast.setInferredType(simplified, inferred_type);
                ast.setRationalConversionOption(simplified, rat_opt);
                ast.setSimplification(pn, simplified);
            }else{
                ast.cancelNary();
            }
        }
        expr_val_scratch.resize(val_start);
    }else if(ts.isMatrix(inferred_type)){
        ValueIndex acc = getValue(ast.arg<0>(pn));
        if(acc != ValueSystem::UNKNOWN){
            for(size_t i = 1; i < nargs; i++){
                ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN){ acc = ValueSystem::UNKNOWN; break; }
                const ValueType at = vs.getType(acc);
                const ValueType vt = vs.getType(v);
                if(at == VT_Matrix && vt == VT_Matrix) acc = vs.mulMatrix(acc, v, rat_opt);
                else if(at == VT_CasNode && vt == VT_Matrix) acc = vs.mulScalarMatrix(acc, v, rat_opt);
                else if(at == VT_Matrix && vt == VT_CasNode) acc = vs.mulScalarMatrix(v, acc, rat_opt);
                else if(at == VT_CasNode && vt == VT_CasNode) acc = vs.mulScalar(acc, v, rat_opt);
                else acc = ValueSystem::UNKNOWN;
                if(acc == ValueSystem::UNKNOWN) break;
            }
            if(acc != ValueSystem::UNKNOWN) makeValue(pn, acc);
        }
    }
}

void Compiler::typeDivision(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DIVIDE ||
           ast.getOp(pn) == Code::OP_FORWARDSLASH ||
           ast.getOp(pn) == Code::OP_FRACTION);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    ParseNode lhs_node = ast.lhs(pn);
    ParseNode rhs_node = ast.rhs(pn);
    if(lhs_node == nullptr || rhs_node == nullptr) return;
    typeExpr(lhs_node);
    typeExpr(rhs_node);

    const TypeIndex lhs_type = ast.getInferredType(lhs_node);
    const TypeIndex rhs_type = ast.getInferredType(rhs_node);
    bool had_error = false;
    if(!ts.supportsNumericOperator(lhs_type)){
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(lhs_type, err_msg);
        err_msg += "\" does not support '/'";
        error(ast.getSelection(lhs_node), err_msg);
    }
    if(!ts.supportsNumericOperator(rhs_type)){
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(rhs_type, err_msg);
        err_msg += "\" does not support '/'";
        error(ast.getSelection(rhs_node), err_msg);
    }
    if(had_error) return;

    ts.resetError();
    const TypeIndex result_type = ts.divResultType(lhs_type, rhs_type, rat_opt);
    if(result_type == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        return;
    }

    ast.setInferredType(pn, result_type);

    if(ts.getTypeKindIndex(result_type) == TKI_Scalar){
        if(ts.is1x1Matrix(lhs_type) && !checkScalarFrom1x1Matrix(lhs_node)) return;
        if(ts.is1x1Matrix(rhs_type) && !checkScalarFrom1x1Matrix(rhs_node)) return;

        ParseNode lhs_eff = ast.getSimplification(lhs_node);
        if(lhs_eff == nullptr) lhs_eff = lhs_node;
        ParseNode rhs_eff = ast.getSimplification(rhs_node);
        if(rhs_eff == nullptr) rhs_eff = rhs_node;

        auto unwrap1x1 = [&](ValueIndex v) noexcept {
            if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
                return vs.readMatrix(v).elems[0];
            return v;
        };
        const bool lhs_val = (ast.getOp(lhs_eff) == Code::OP_VALUE);
        const bool rhs_val = (ast.getOp(rhs_eff) == Code::OP_VALUE);
        if(rhs_val && vs.isNumericZero(unwrap1x1(ast.getValueIndex(rhs_eff)))){
            error(ast.getSelection(rhs_node), "Division by zero");
            return;
        }
        if(lhs_val && rhs_val){
            makeValue(pn, vs.divScalar(unwrap1x1(ast.getValueIndex(lhs_eff)), unwrap1x1(ast.getValueIndex(rhs_eff)), rat_opt));
        }else if(rhs_val && vs.isOne(unwrap1x1(ast.getValueIndex(rhs_eff)))){
            ast.setSimplification(pn, lhs_eff);
        }
    }else if(ts.isMatrix(result_type)){
        if(ts.is1x1Matrix(rhs_type) && !checkScalarFrom1x1Matrix(rhs_node)) return;
        const ValueIndex lv = getValue(lhs_node);
        ValueIndex rv = getValue(rhs_node);
        if(rv != ValueSystem::UNKNOWN){
            if(vs.getType(rv) == VT_Matrix && vs.readMatrix(rv).rows == 1 && vs.readMatrix(rv).cols == 1)
                rv = vs.readMatrix(rv).elems[0];
            if(vs.isNumericZero(rv)){
                error(ast.getSelection(rhs_node), "Division by zero");
                return;
            }
            if(lv != ValueSystem::UNKNOWN && vs.getType(lv) == VT_Matrix){
                const ValueIndex folded = vs.divMatrixScalar(lv, rv, rat_opt);
                if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
            }
        }
    }
}

void Compiler::typeLogicalNot(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LOGICAL_NOT);
    ParseNode child_node = ast.child(pn);
    if(child_node == nullptr) return;
    typeExpr(child_node);

    const TypeIndex child_type = ast.getInferredType(child_node);
    if(!ts.supportsBoolOperator(child_type)){
        std::string err_msg = "Type \"";
        ts.writeType(child_type, err_msg);
        err_msg += "\" does not support '¬'";
        error(ast.getSelection(child_node), err_msg);
        return;
    }

    ast.setInferredType(pn, child_type);

    const TypeKindIndex kind = ts.getTypeKindIndex(child_type);
    if(kind == TKI_Bool || kind == TKI_SymBool){
        ParseNode eff = ast.getSimplification(child_node);
        if(eff == nullptr) eff = child_node;
        if(ast.getOp(eff) == Code::OP_VALUE){
            makeValue(pn, vs.logicalNot(ast.getValueIndex(eff)));
        }else if(ast.getOp(eff) == Code::OP_LOGICAL_NOT){
            const TypeKindIndex inner_kind = ts.getTypeKindIndex(ast.getInferredType(eff));
            if(inner_kind == TKI_Bool || inner_kind == TKI_SymBool){
                ParseNode inner = ast.child(eff);
                ParseNode inner_eff = ast.getSimplification(inner);
                ast.setSimplification(pn, inner_eff != nullptr ? inner_eff : inner);
            }
        }
    }
}

template<bool IsAnd>
void Compiler::typeLogicalNary(ParseNode pn) {
    constexpr Code::Op op = IsAnd ? Code::OP_LOGICAL_AND : Code::OP_LOGICAL_OR;
    constexpr const char* op_sym = IsAnd ? "∧" : "∨";
    assert(ast.getOp(pn) == op);

    const size_t nargs = ast.getNumArgs(pn);
    bool had_error = false;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        if(child_node == nullptr){ had_error = true; continue; }
        typeExpr(child_node);
        if(ts.supportsBoolOperator(ast.getInferredType(child_node))) continue;
        had_error = true;
        std::string err_msg = "Type \"";
        ts.writeType(ast.getInferredType(child_node), err_msg);
        err_msg += "\" does not support '";
        err_msg += op_sym;
        err_msg += '\'';
        error(ast.getSelection(child_node), err_msg);
    }
    if(had_error) return;

    assert(nargs >= 2);
    ts.resetError();
    TypeIndex inferred_type = ast.getInferredType(ast.arg<0>(pn));
    for(size_t i = 1; i < nargs; i++){
        ParseNode child_node = ast.arg(pn, i);
        TypeIndex result_type = ts.boolResultType(inferred_type, ast.getInferredType(child_node));
        if(result_type == TypeSystem::ERROR){
            error(ast.getSelection(child_node), ts.errorMessage());
            return;
        }
        inferred_type = result_type;
    }

    ast.setInferredType(pn, inferred_type);

    const TypeKindIndex result_kind = ts.getTypeKindIndex(inferred_type);
    if(result_kind == TKI_Bool || result_kind == TKI_SymBool){
        // Flatten nested same-op Boolean chains and fold adjacent OP_VALUE runs via KiCAS2 ROBDDs,
        // dropping identity elements (true in ∧, false in ∨) and preserving left-to-right order
        // for runtime short-circuiting.
        const size_t val_start = expr_val_scratch.size();
        ast.prepareNary();
        size_t reduced_count = 0;
        bool flattened = false;
        bool folded_any = false;
        bool short_circuited = false;
        ParseNode pending_val_node = nullptr;

        auto isIdentity = [&](ValueIndex v) noexcept { return IsAnd ? vs.isTrue(v) : vs.isFalse(v); };
        auto isAbsorbing = [&](ValueIndex v) noexcept { return IsAnd ? vs.isFalse(v) : vs.isTrue(v); };

        auto flush_run = [&]() {
            if(pending_val_node == nullptr) return;
            const size_t run_len = expr_val_scratch.size() - val_start;
            ValueIndex val = ValueSystem::UNKNOWN;
            ParseNode emit_node = pending_val_node;
            if(run_len == 0){
                val = ast.getValueIndex(pending_val_node);
            }else{
                folded_any = true;
                const std::span<const ValueIndex> run(expr_val_scratch.data() + val_start, run_len);
                val = IsAnd ? vs.logicalAnd(run) : vs.logicalOr(run);
                expr_val_scratch.resize(val_start);
                emit_node = nullptr;
            }
            pending_val_node = nullptr;

            if(isIdentity(val)){
                folded_any = true;
                return;
            }
            if(reduced_count == 0 && isAbsorbing(val)){
                short_circuited = true;
                return;
            }
            if(emit_node == nullptr){
                emit_node = ast.addTerminal(Code::OP_VALUE, ast.getSelection(pn));
                ast.setValueIndex(emit_node, val);
                ast.setInferredType(emit_node, inferred_type);
            }
            ast.addNaryChild(emit_node);
            ++reduced_count;
        };

        auto collect = [&](auto&& self, ParseNode node) -> void {
            if(short_circuited) return;
            ParseNode eff = ast.getSimplification(node);
            if(eff == nullptr) eff = node;
            const TypeKindIndex eff_kind = ts.getTypeKindIndex(ast.getInferredType(eff));
            if(ast.getOp(eff) == op && (eff_kind == TKI_Bool || eff_kind == TKI_SymBool)){
                flattened = true;
                const size_t n = ast.getNumArgs(eff);
                for(size_t i = 0; i < n; i++) self(self, ast.arg(eff, i));
            }else if(ast.getOp(eff) == Code::OP_VALUE){
                if(pending_val_node == nullptr){
                    pending_val_node = eff;
                }else{
                    if(expr_val_scratch.size() == val_start)
                        expr_val_scratch.push_back(ast.getValueIndex(pending_val_node));
                    expr_val_scratch.push_back(ast.getValueIndex(eff));
                }
            }else{
                flush_run();
                if(short_circuited) return;
                ast.addNaryChild(eff);
                ++reduced_count;
            }
        };
        for(size_t i = 0; i < nargs; i++) collect(collect, ast.arg(pn, i));
        if(!short_circuited) flush_run();

        if(short_circuited){
            ast.cancelNary();
            makeValue(pn, IsAnd ? ValueSystem::FALSE : ValueSystem::TRUE);
        }else if(reduced_count == 0){
            // Every operand was an identity literal (e.g. true ∧ true, false ∨ false)
            ast.cancelNary();
            makeValue(pn, IsAnd ? ValueSystem::TRUE : ValueSystem::FALSE);
        }else if(reduced_count == 1){
            ParseNode sole = ast.popNaryChild();
            ast.cancelNary();
            ast.setSimplification(pn, sole);
        }else if(flattened || folded_any){
            ParseNode simplified = ast.finishNary(op, ast.getSelection(pn));
            ast.setInferredType(simplified, inferred_type);
            ast.setSimplification(pn, simplified);
        }else{
            ast.cancelNary();
        }
        expr_val_scratch.resize(val_start);
    }
}

template<bool IsEqual>
void Compiler::typeEquality(ParseNode pn) {
    assert(ast.getOp(pn) == (IsEqual ? Code::OP_EQUAL_TO : Code::OP_NOT_EQUAL));
    ParseNode lhs_node = ast.lhs(pn);
    ParseNode rhs_node = ast.rhs(pn);
    if(lhs_node == nullptr || rhs_node == nullptr) return;
    typeExpr(lhs_node);
    typeExpr(rhs_node);

    const TypeIndex lhs_type = ast.getInferredType(lhs_node);
    const TypeIndex rhs_type = ast.getInferredType(rhs_node);
    const TypeKindIndex lhs_kind = ts.getTypeKindIndex(lhs_type);
    const TypeKindIndex rhs_kind = ts.getTypeKindIndex(rhs_type);

    if(lhs_type == TypeSystem::INVALID || rhs_type == TypeSystem::INVALID) return;

    auto isConcreteComparable = [](TypeKindIndex k) noexcept {
        return k == TKI_Scalar || k == TKI_Bool || k == TKI_String || k == TKI_Unknown ||
               k == TKI_DenseMatrix || k == TKI_SparseMatrix || k == TKI_SymMatrix;
    };
    const bool both_matrix = ts.isMatrix(lhs_type) && ts.isMatrix(rhs_type);

    if(!isConcreteComparable(lhs_kind) || !isConcreteComparable(rhs_kind) ||
       (lhs_kind != TKI_Unknown && rhs_kind != TKI_Unknown && lhs_kind != rhs_kind && !both_matrix)){
        std::string err_msg = "Cannot compare types \"";
        ts.writeType(lhs_type, err_msg);
        err_msg += "\" and \"";
        ts.writeType(rhs_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(pn), err_msg);
        return;
    }

    ast.setInferredType(pn, TypeSystem::BOOLEAN);

    ParseNode lhs_eff = ast.getSimplification(lhs_node);
    if(lhs_eff == nullptr) lhs_eff = lhs_node;
    ParseNode rhs_eff = ast.getSimplification(rhs_node);
    if(rhs_eff == nullptr) rhs_eff = rhs_node;
    if(ast.getOp(lhs_eff) == Code::OP_VALUE && ast.getOp(rhs_eff) == Code::OP_VALUE){
        const ValueIndex res = vs.compareEquality(ast.getValueIndex(lhs_eff), ast.getValueIndex(rhs_eff), IsEqual);
        if(res != ValueSystem::UNKNOWN) makeValue(pn, res);
    }
}

template<bool IsGreater>
void Compiler::typeOrdering(ParseNode pn) {
    assert(ast.getOp(pn) == (IsGreater ? Code::OP_GREATER : Code::OP_LESS));
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);
    const size_t flag = ast.getParserFlag(pn);

    bool had_error = false;
    bool all_values = true;
    for(size_t i = 0; i < nargs; i++){
        ParseNode child = ast.arg(pn, i);
        if(child == nullptr){ had_error = true; continue; }
        typeExpr(child);

        const TypeIndex child_type = ast.getInferredType(child);
        const TypeKindIndex kind = ts.getTypeKindIndex(child_type);
        if(child_type == TypeSystem::INVALID){ had_error = true; continue; }
        if(kind != TKI_Scalar && kind != TKI_Unknown){
            had_error = true;
            std::string err_msg = "Ordering comparison requires scalar operand, not type \"";
            ts.writeType(child_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(child), err_msg);
            continue;
        }

        ParseNode eff = ast.getSimplification(child);
        if(eff == nullptr) eff = child;
        if(ast.getOp(eff) != Code::OP_VALUE) all_values = false;
    }
    if(had_error) return;

    ast.setInferredType(pn, TypeSystem::BOOLEAN);

    if(all_values){
        ValueIndex prev = ValueSystem::UNKNOWN;
        for(size_t i = 0; i < nargs; i++){
            ParseNode eff = ast.getSimplification(ast.arg(pn, i));
            if(eff == nullptr) eff = ast.arg(pn, i);
            const ValueIndex cur = ast.getValueIndex(eff);
            if(i > 0){
                const bool allow_equal = ((flag >> (i - 1)) & 1) != 0;
                const ValueIndex res = vs.compareOrder(prev, cur, IsGreater, allow_equal);
                if(res == ValueSystem::UNKNOWN) return;
                if(res == ValueSystem::FALSE){
                    makeValue(pn, ValueSystem::FALSE);
                    return;
                }
            }
            prev = cur;
        }
        makeValue(pn, ValueSystem::TRUE);
    }
}

void Compiler::typeUnaryMath(ParseNode pn) {
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    const ComplexSupportOption complex_opt = rsc().settings.getComplexSupportOption();
    ast.setMathOptions(pn, rat_opt, complex_opt);

    ParseNode child_node = ast.child(pn);
    if(child_node == nullptr) return;
    typeExpr(child_node);

    const TypeIndex child_type = ast.getInferredType(child_node);
    ts.resetError();
    const TypeIndex result_type = ts.unaryMathResultType(ast.getOp(pn), child_type, complex_opt);
    if(result_type == TypeSystem::ERROR){
        error(ast.getSelection(child_node), ts.errorMessage());
        return;
    }

    ast.setInferredType(pn, result_type);

    if(ts.isMatrix(child_type) && (ast.getOp(pn) == Code::OP_ABS || ast.getOp(pn) == Code::OP_EXP)){
        const ValueIndex val = getValue(child_node);
        if(val != ValueSystem::UNKNOWN && vs.getType(val) == VT_Matrix){
            const ValueIndex folded = (ast.getOp(pn) == Code::OP_ABS)
                ? vs.determinantMatrix(val, rat_opt)
                : vs.expMatrix(val);
            if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
        }
        return;
    }

    if(ts.getTypeKindIndex(result_type) == TKI_Scalar){
        ParseNode eff = ast.getSimplification(child_node);
        if(eff == nullptr) eff = child_node;
        if(ast.getOp(eff) == Code::OP_VALUE){
            const ValueIndex val = ast.getValueIndex(eff);
            if(const char* dom_err = vs.checkUnaryMathDomain(ast.getOp(pn), val, complex_opt)){
                error(ast.getSelection(pn), dom_err);
                return;
            }
            ValueIndex folded = vs.unaryScalarMath(ast.getOp(pn), val, rat_opt);
            if(folded == ValueSystem::UNKNOWN) return;
            if(vs.isNan(folded)){
                error(ast.getSelection(pn), "Math domain error");
                return;
            }
            makeValue(pn, folded);
        }
    }
}

void Compiler::typeBinaryMath(ParseNode pn) {
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    const ComplexSupportOption complex_opt = rsc().settings.getComplexSupportOption();
    const ZeroToZeroPowerOption zero_pow_opt = rsc().settings.getZeroToZeroPowerOption();
    ast.setMathOptions(pn, rat_opt, complex_opt, zero_pow_opt);

    ParseNode lhs_node = ast.lhs(pn);
    ParseNode rhs_node = ast.rhs(pn);
    if(lhs_node == nullptr || rhs_node == nullptr) return;

    const Code::Op op = ast.getOp(pn);
    if(op == Code::OP_POWER && ast.getOp(rhs_node) == Code::OP_TRANSPOSE && ast.getNumArgs(rhs_node) == 0){
        typeExpr(lhs_node);
        ts.resetError();
        const TypeIndex res = ts.transposeResultType(ast.getInferredType(lhs_node));
        if(res == TypeSystem::ERROR){
            error(ast.getSelection(pn), ts.errorMessage());
            return;
        }
        ast.setInferredType(pn, res);
        const ValueIndex v = getValue(lhs_node);
        if(v != ValueSystem::UNKNOWN){
            if(vs.getType(v) == VT_Matrix) makeValue(pn, vs.transposeMatrix(v));
            else if(vs.getType(v) == VT_CasNode) makeValue(pn, v);
        }
        return;
    }

    typeExpr(lhs_node);
    typeExpr(rhs_node);

    ParseNode lhs_eff = ast.getSimplification(lhs_node);
    if(lhs_eff == nullptr) lhs_eff = lhs_node;
    ParseNode rhs_eff = ast.getSimplification(rhs_node);
    if(rhs_eff == nullptr) rhs_eff = rhs_node;
    const bool lhs_val = (ast.getOp(lhs_eff) == Code::OP_VALUE);
    const bool rhs_val = (ast.getOp(rhs_eff) == Code::OP_VALUE);
    const bool rhs_is_nonneg_int = rhs_val && vs.isNonNegativeIntegerNumeric(ast.getValueIndex(rhs_eff));

    const TypeIndex lhs_type = ast.getInferredType(lhs_node);
    const TypeIndex rhs_type = ast.getInferredType(rhs_node);
    if(op == Code::OP_POWER && ts.isMatrix(lhs_type)){
        if(ts.getTypeKindIndex(rhs_type) != TKI_Unknown && !ts.isInteger(rhs_type)){
            std::string err_msg = "Matrix exponent must be an integer, found type \"";
            ts.writeType(rhs_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(rhs_node), err_msg);
            return;
        }
        const ValueIndex r = ts.matRows(lhs_type);
        const ValueIndex c = ts.matCols(lhs_type);
        if(r != ValueSystem::UNKNOWN && c != ValueSystem::UNKNOWN &&
           r != ValueSystem::AUTODIM && c != ValueSystem::AUTODIM &&
           !vs.isEqual(r, c)){
            error(ast.getSelection(pn), "Matrix power requires a square matrix");
            return;
        }
        TypeIndex elem_type = ts.matEType(lhs_type);
        if(!rhs_is_nonneg_int){
            const TypeIndex promoted = (rat_opt == RationalConversionOption::ARBITRARY_PRECISION)
                ? TypeSystem::RATIONAL : TypeSystem::FLOAT;
            elem_type = ts.commonParent(elem_type, promoted);
        }
        ast.setInferredType(pn, ts.matrix(elem_type, r, c));
        if(lhs_val && rhs_val){
            const ValueIndex lv = ast.getValueIndex(lhs_eff);
            const ValueIndex rv = ast.getValueIndex(rhs_eff);
            int64_t exp = 0;
            if(vs.getType(lv) == VT_Matrix && vs.extractInt64(rv, exp)){
                const ValueIndex folded = vs.powerMatrix(lv, exp, rat_opt);
                if(folded == ValueSystem::UNKNOWN){
                    error(ast.getSelection(pn), "Matrix is singular and cannot be inverted");
                    return;
                }
                makeValue(pn, folded);
            }
        }
        return;
    }

    ts.resetError();
    const TypeIndex result_type = ts.binaryMathResultType(
        op, lhs_type, rhs_type,
        complex_opt, rat_opt, rhs_is_nonneg_int);
    if(result_type == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        return;
    }

    ast.setInferredType(pn, result_type);

    if(op == Code::OP_POWER && ts.isMatrix(rhs_type)){
        if(lhs_val && rhs_val){
            const ValueIndex folded = vs.scalarPowMatrix(ast.getValueIndex(lhs_eff), ast.getValueIndex(rhs_eff));
            if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
        }
        return;
    }

    if(ts.getTypeKindIndex(result_type) == TKI_Scalar){
        if(rhs_val && (op == Code::OP_MODULUS || op == Code::OP_ROOT)
           && vs.isNumericZero(ast.getValueIndex(rhs_eff))){
            error(ast.getSelection(rhs_node), "Division by zero");
            return;
        }
        if(lhs_val && rhs_val){
            if(const char* dom_err = vs.checkBinaryMathDomain(
                   op, ast.getValueIndex(lhs_eff), ast.getValueIndex(rhs_eff), complex_opt, zero_pow_opt)){
                error(ast.getSelection(pn), dom_err);
                return;
            }
            ValueIndex folded = vs.binaryScalarMath(
                op, ast.getValueIndex(lhs_eff), ast.getValueIndex(rhs_eff), rat_opt, zero_pow_opt);
            if(vs.isNan(folded)){
                error(ast.getSelection(pn), "Math domain error");
                return;
            }
            makeValue(pn, folded);
        }
    }
}

template<bool IsSum>
void Compiler::typeBigOp(ParseNode pn) {
    assert(ast.getOp(pn) == (IsSum ? Code::OP_SUMMATION : Code::OP_PRODUCT));
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    ParseNode assign = ast.arg<0>(pn);
    ParseNode stop = ast.arg<1>(pn);
    ParseNode body = ast.arg<2>(pn);
    if(assign == nullptr || ast.getOp(assign) != Code::OP_ASSIGN) return;

    ParseNode id = ast.lhs(assign);
    ParseNode start = ast.rhs(assign);

    auto checkIntBound = [&](ParseNode bound) {
        if(bound == nullptr) return;
        typeExpr(bound);
        const TypeIndex t = ast.getInferredType(bound);
        const TypeKindIndex kind = ts.getTypeKindIndex(t);
        if(kind == TKI_Unknown || t == TypeSystem::INVALID) return;
        if(kind != TKI_Scalar || !ts.isSubtype(t, TypeSystem::INT)){
            std::string err_msg = IsSum ? "Summation bound must be an integer, not type \""
                                        : "Product bound must be an integer, not type \"";
            ts.writeType(t, err_msg);
            err_msg += '"';
            error(ast.getSelection(bound), err_msg);
        }
    };

    checkIntBound(start);
    checkIntBound(stop);

    if(id != nullptr){
        if(Symbol* sym = ast.getSym(id)){
            sym->type = TypeSystem::INT;
            sym->value = ValueSystem::UNKNOWN;
        }
        ast.setInferredType(id, TypeSystem::INT);
    }

    increaseLexicalDepth();
    if(body != nullptr) typeExpr(body);
    decreaseLexicalDepth();

    if(body == nullptr) return;
    const TypeIndex body_type = ast.getInferredType(body);
    const TypeKindIndex body_kind = ts.getTypeKindIndex(body_type);
    if(body_kind == TKI_Scalar || body_kind == TKI_Unknown){
        ast.setInferredType(pn, body_type);
    }else if(body_type != TypeSystem::INVALID){
        std::string err_msg = IsSum ? "Summation body must be scalar, not type \""
                                    : "Product body must be scalar, not type \"";
        ts.writeType(body_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(body), err_msg);
    }
}

void Compiler::typeDecimal(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DECIMAL_LITERAL);
    const RationalConversionOption opt = rsc().settings.getRationalConversionOption();
    if(opt == RationalConversionOption::ARBITRARY_PRECISION){
        ast.setInferredType(pn, TypeSystem::RATIONAL);

        Typeset::Selection sel = ast.getSelection(pn);
        makeValue(pn, vs.createRationalFromDecimal(sel.strView()));
    }else{
        ast.setInferredType(pn, TypeSystem::FLOAT);

        Typeset::Selection sel = ast.getSelection(pn);
        makeValue(pn, vs.createFloatFromDecimal(sel.strView(), opt));
    }
}

static bool exprReferencesSymbol(const Code::ParseTree& ast, ParseNode pn, const Symbol* target) noexcept {
    if(pn == nullptr || target == nullptr) return false;
    if(ast.getOp(pn) == Code::OP_IDENTIFIER && ast.getSym(pn) == target) return true;
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        if(exprReferencesSymbol(ast, ast.arg(pn, i), target)) return true;
    }
    return false;
}

void Compiler::typeCases(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CASES);
    const size_t nargs = ast.getNumArgs(pn);
    const size_t nrows = nargs / 2;
    if(nrows == 0){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
        return;
    }

    // 1. Type-check all conditions and detect any statically selected branch
    size_t static_true_row = NONE;
    bool all_prior_false = true;
    for(size_t r = 0; r < nrows; r++){
        ParseNode cond = ast.arg(pn, 2 * r + 1);
        typeExpr(cond);
        const TypeIndex cond_type = ast.getInferredType(cond);
        const TypeKindIndex cond_kind = ts.getTypeKindIndex(cond_type);
        if(cond_kind != TKI_Bool && cond_kind != TKI_SymBool && cond_kind != TKI_Unknown){
            std::string err_msg = "Conditional value condition must be Boolean, not type \"";
            ts.writeType(cond_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(cond), err_msg);
        }
        if(all_prior_false){
            const ValueIndex cv = getValue(cond);
            if(vs.isTrue(cv)){
                static_true_row = r;
                all_prior_false = false;
            }else if(!vs.isFalse(cv)){
                all_prior_false = false;
            }
        }
    }

    if(all_prior_false){
        error(ast.getSelection(pn), "No condition satisfied in conditional value");
    }

    // 2. When deducing a recursive function's return type, type non-recursive branches first
    const Symbol* current_fn_sym = nullptr;
    if(current_fn_type != TypeSystem::INVALID &&
       ts.getReturnType(current_fn_type) == TypeSystem::UNINITIALISED){
        ParseNode fn_node = ts.getFuncNode(current_fn_type);
        if(fn_node != nullptr && ast.getOp(fn_node) == Code::OP_ALGORITHM)
            current_fn_sym = ast.getSym(ast.algName(fn_node));
    }

    TypeIndex unified = TypeSystem::INVALID;
    auto unifyBranch = [&](ParseNode val) {
        typeExpr(val);
        const TypeIndex val_type = ast.getInferredType(val);
        if(unified == TypeSystem::INVALID){
            unified = val_type;
        }else{
            ts.resetError();
            unified = ts.commonParent(unified, val_type);
            if(unified == TypeSystem::ERROR){
                error(ast.getSelection(pn), ts.errorMessage());
                unified = TypeSystem::UNKNOWN;
            }
        }
    };

    if(current_fn_sym != nullptr){
        std::vector<size_t> deferred_rows;
        for(size_t r = 0; r < nrows; r++){
            ParseNode val = ast.arg(pn, 2 * r);
            if(exprReferencesSymbol(ast, val, current_fn_sym)){
                deferred_rows.push_back(r);
            }else{
                unifyBranch(val);
            }
        }
        if(unified != TypeSystem::INVALID && unified != TypeSystem::ERROR)
            ts.setReturnType(current_fn_type, unified);
        for(size_t r : deferred_rows)
            unifyBranch(ast.arg(pn, 2 * r));
    }else{
        for(size_t r = 0; r < nrows; r++)
            unifyBranch(ast.arg(pn, 2 * r));
    }

    if(unified == TypeSystem::INVALID) unified = TypeSystem::UNKNOWN;
    ast.setInferredType(pn, unified);

    if(static_true_row != NONE){
        const ValueIndex v = getValue(ast.arg(pn, 2 * static_true_row));
        if(v != ValueSystem::UNKNOWN) makeValue(pn, v);
    }
}

void Compiler::typeIdentifier(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTIFIER ||
           ast.getOp(pn) == Code::OP_SYMBOLIC_VAR ||
           ast.getOp(pn) == Code::OP_ACCESSED_VAR);

    Symbol* sym = ast.getSym(pn);
    if(sym == nullptr) return;

    TypeIndex type_index = sym->type;
    ValueIndex value_index = sym->value;
    if(sym->module_id != rsc().module_id){
        importSymbolTypeAndValue(sym->getOriginalSymbol(), type_index, value_index);
    }

    if(type_index == TypeSystem::UNINITIALISED){
        error(ast.getSelection(pn), "Variable referenced before assignment");
        if(sym->module_id == rsc().module_id) sym->type = TypeSystem::UNKNOWN;
        type_index = TypeSystem::UNKNOWN;
    }else if(type_index == TypeSystem::INVALID){
        if(sym->module_id == rsc().module_id) sym->type = TypeSystem::UNKNOWN;
        type_index = TypeSystem::UNKNOWN;
    }

    ast.setInferredType(pn, type_index);

    if(value_index != ValueSystem::UNKNOWN)
        makeValue(pn, value_index);
}

void Compiler::typeIdentity(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTITY_AUTOSIZE);
    ast.setInferredType(pn, ts.matrix(TypeSystem::INT, ValueSystem::AUTODIM, ValueSystem::AUTODIM));
    rsc().deferred_formats.push_back({ast.getSelection(pn), SEM_PREDEFINEDMAT});
    request_refinement = true;
}

void Compiler::typeSymImplicitDeclaration(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTIFIER || ast.getOp(pn) == Code::OP_SYMBOLIC_VAR);

    Symbol* sym = ast.getSym(pn);
    if(sym == nullptr) return;
    TypeIndex type_index = sym->type;
    // assert(type_index != TypeSystem::UNINITIALISED);  // Symbol resolution set type
    ast.setInferredType(pn, type_index);

    const std::string id = ast.getSelection(pn).str();
    ValueIndex value = vs.createSymbol(id);
    sym->value = value;
    makeValue(pn, value);
}

void Compiler::typeImaginary(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IMAGINARY);
    ast.setInferredType(pn, TypeSystem::COMPLEX_INT);
}

void Compiler::typeInt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_INTEGER_LITERAL);
    ast.setInferredType(pn, TypeSystem::INT);

    Typeset::Selection sel = ast.getSelection(pn);
    makeValue(pn, vs.createInteger(sel.strView()));
}

void Compiler::typeIntegerScientificLiteral(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_INTEGER_SCIENTIFIC_LITERAL);
    ast.setInferredType(pn, TypeSystem::INT);

    Typeset::Selection sel = ast.getSelection(pn);
    makeValue(pn, vs.createIntegerScientific(sel.strView()));
}

void Compiler::typeMatrix(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_MATRIX);

    const size_t nrows = ast.matrixRows(pn);
    const size_t ncols = ast.matrixCols(pn);
    const size_t nargs = nrows * ncols;
    assert(nargs == ast.getNumArgs(pn));

    ParseNode first_elem = ast.arg<0>(pn);
    typeExpr(first_elem);
    TypeIndex unified_type = ts.blockEType(ast.getInferredType(first_elem));
    ts.resetError();
    for(size_t i = 1; i < nargs; i++){
        ParseNode elem = ast.arg(pn, i);
        typeExpr(elem);
        TypeIndex elem_type = ts.blockEType(ast.getInferredType(elem));
        unified_type = ts.commonParent(unified_type, elem_type);

        if(unified_type == TypeSystem::ERROR){
            error(ast.getSelection(pn), ts.errorMessage());
            return;
        }
    }

    const size_t col_frame_start = col_dims.size();
    const size_t row_frame_start = row_dims.size();
    ast.setMatrixFrames(pn, row_frame_start, col_frame_start);
    col_dims.resize(col_dims.size() + ncols);
    row_dims.resize(row_dims.size() + nrows);

    // Within a row, each entry must have the same row count
    for(size_t i = 0; i < nrows; i++){
        const size_t first_elem_index = i * ncols;
        ParseNode first_elem = ast.arg(pn, first_elem_index);
        ValueIndex row_count = blockRowsWithScalarExpansions(first_elem);
        for(size_t j = 1; j < ncols; j++){
            const size_t elem_index = first_elem_index + j;
            ParseNode elem = ast.arg(pn, elem_index);
            ValueIndex elem_row_count = blockRowsWithScalarExpansions(elem);
            row_count = vs.unifyDims(row_count, elem_row_count);
        }

        row_dims[row_frame_start + i] = row_count;
    }

    // Within a column, each entry must have the same col count
    for(size_t i = 0; i < ncols; i++){
        const size_t first_elem_index = i;
        ParseNode first_elem = ast.arg(pn, first_elem_index);
        ValueIndex col_count = blockColsWithScalarExpansions(first_elem);
        for(size_t j = 1; j < nrows; j++){
            const size_t elem_index = first_elem_index + j*ncols;
            ParseNode elem = ast.arg(pn, elem_index);
            ValueIndex elem_col_count = blockColsWithScalarExpansions(elem);
            col_count = vs.unifyDims(col_count, elem_col_count);
        }

        col_dims[col_frame_start + i] = col_count;
    }

    // Result rows is sum of row count over rows
    ValueIndex row_sum = row_dims[row_frame_start];
    for(size_t i = row_frame_start+1; i < row_dims.size(); i++)
        row_sum = vs.addDim(row_sum, row_dims[i]);

    // Result cols is sum of col count over cols
    ValueIndex col_sum = col_dims[col_frame_start];
    for(size_t i = col_frame_start+1; i < col_dims.size(); i++)
        col_sum = vs.addDim(col_sum, col_dims[i]);

    TypeIndex type = ts.matrix(unified_type, row_sum, col_sum);
    ast.setInferredType(pn, type);

    // Wait for 2nd pass to assign values
    request_refinement = true;
}

template<Code::Op op>
void Compiler::typeIrrationalValue(ParseNode pn, KiCAS2::FloatingPoint approx) {
    assert(ast.getOp(pn) == op);

    const bool to_float_immediately =
        (rsc().settings.getIrrationalConversionOption() == IrrationalConversionOption::CONVERT_TO_FLOAT);

    if(to_float_immediately){
        ast.setInferredType(pn, TypeSystem::FLOAT);
        makeValue(pn, vs.createFloat(approx));
    }else{
        ast.setInferredType(pn, TypeSystem::REAL);
        makeValue(pn, vs.createIrrationalNumber<op>());
    }
}

void Compiler::typeRationalScientificLiteral(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RATIONAL_SCIENTIFIC_LITERAL);
    const RationalConversionOption opt = rsc().settings.getRationalConversionOption();

    if(opt == RationalConversionOption::ARBITRARY_PRECISION){
        ast.setInferredType(pn, TypeSystem::RATIONAL);

        Typeset::Selection sel = ast.getSelection(pn);
        makeValue(pn, vs.createRationalFromScientificDecimal(sel.strView()));
    }else{
        ast.setInferredType(pn, TypeSystem::FLOAT);

        Typeset::Selection sel = ast.getSelection(pn);
        makeValue(pn, vs.createFloatFromScientificDecimal(sel.strView(), opt));
    }
}

void Compiler::typeReassignment(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_REASSIGN);

    ParseNode lhs = ast.lhs(pn);
    if(lhs == nullptr) return;
    if(ast.getOp(lhs) == Code::OP_SUBSCRIPT_ACCESS){
        typeSubscriptAccess(lhs);
        typeExprTop(ast.rhs(pn));
        ParseNode base = ast.arg<0>(lhs);
        if(base != nullptr && ast.getOp(base) == Code::OP_IDENTIFIER){
            if(Symbol* sym = ast.getSym(base)){
                if(sym->is_const){
                    error(ast.getSelection(base), "Cannot modify constant variable");
                    return;
                }
                const TypeIndex rhs_elem = ts.blockEType(ast.getInferredType(ast.rhs(pn)));
                if(ts.isMatrix(sym->type)){
                    const TypeIndex widened = ts.commonParent(ts.matEType(sym->type), rhs_elem);
                    if(widened != TypeSystem::ERROR)
                        sym->type = ts.matrix(widened, ts.matRows(sym->type), ts.matCols(sym->type));
                }else if(ts.getTypeKindIndex(sym->type) == TKI_Scalar){
                    const TypeIndex widened = ts.commonParent(sym->type, rhs_elem);
                    if(widened != TypeSystem::ERROR) sym->type = widened;
                }
            }
        }
        return;
    }

    Symbol* sym = ast.getSym(lhs);
    if(sym == nullptr) return;
    TypeIndex expected = sym->type;
    if(expected == TypeSystem::UNINITIALISED || expected == TypeSystem::INVALID){
        typeExprTop(ast.rhs(pn));
        sym->type = ast.getInferredType(ast.rhs(pn));
        ast.setInferredType(lhs, sym->type);
        return;
    }

    const TypeKindIndex expected_kind = ts.getTypeKindIndex(expected);
    if(expected_kind == TKI_Function || expected_kind == TKI_FunctionSet){
        typeExprTop(ast.rhs(pn));
        const TypeIndex rhs_type = ast.getInferredType(ast.rhs(pn));
        const TypeKindIndex rhs_kind = ts.getTypeKindIndex(rhs_type);
        if(rhs_kind == TKI_Function || rhs_kind == TKI_FunctionSet){
            sym->type = ts.commonParent(expected, rhs_type);
            ast.setInferredType(lhs, sym->type);
            return;
        }
        if(rhs_kind == TKI_Unknown) return;
        std::string err_msg = "Cannot assign type \"";
        ts.writeType(rhs_type, err_msg);
        err_msg += "\" to function variable";
        error(ast.getSelection(ast.rhs(pn)), err_msg);
        return;
    }

    typeCheck(ast.rhs(pn), expected);
    ast.setInferredType(lhs, expected);
}

void Compiler::typeElementwiseAssignment(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ELEMENTWISE_ASSIGNMENT);
    ParseNode lhs = ast.lhs(pn);
    ParseNode rhs = ast.rhs(pn);
    if(lhs == nullptr || ast.getOp(lhs) != Code::OP_SUBSCRIPT_ACCESS) return;

    ParseNode base = ast.arg<0>(lhs);
    typeExpr(base);
    Symbol* base_sym = (base != nullptr && ast.getOp(base) == Code::OP_IDENTIFIER) ? ast.getSym(base) : nullptr;
    if(base_sym != nullptr && base_sym->is_const){
        error(ast.getSelection(base), "Cannot modify constant variable");
        return;
    }

    const size_t nsubs = ast.getNumArgs(lhs) - 1;
    increaseLexicalDepth();
    for(size_t i = 0; i < nsubs; i++){
        ParseNode sub = ast.arg(lhs, i + 1);
        if(sub != nullptr && ast.getOp(sub) == Code::OP_IDENTIFIER){
            if(Symbol* sym = ast.getSym(sub)){
                sym->type = TypeSystem::INT;
                sym->value = ValueSystem::UNKNOWN;
            }
            ast.setInferredType(sub, TypeSystem::INT);
        }else if(sub != nullptr){
            typeExpr(sub);
        }
    }
    if(rhs != nullptr) typeExprTop(rhs);
    decreaseLexicalDepth();

    if(base_sym != nullptr && rhs != nullptr){
        const TypeIndex rhs_elem = ts.blockEType(ast.getInferredType(rhs));
        if(ts.isMatrix(base_sym->type)){
            const TypeIndex widened = ts.commonParent(ts.matEType(base_sym->type), rhs_elem);
            if(widened != TypeSystem::ERROR)
                base_sym->type = ts.matrix(widened, ts.matRows(base_sym->type), ts.matCols(base_sym->type));
        }else if(ts.getTypeKindIndex(base_sym->type) == TKI_Scalar){
            const TypeIndex widened = ts.commonParent(base_sym->type, rhs_elem);
            if(widened != TypeSystem::ERROR) base_sym->type = widened;
        }
    }
}

void Compiler::typeRangedForStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RANGED_FOR);
    ParseNode var_id = ast.arg<0>(pn);
    ParseNode coll = ast.arg<1>(pn);
    ParseNode body = ast.arg<2>(pn);

    typeExprTop(coll);
    const TypeIndex coll_type = (coll != nullptr) ? ast.getInferredType(coll) : TypeSystem::UNKNOWN;
    if(ts.isMatrix(coll_type)){
        int64_t r = 0, c = 0;
        if(vs.extractInt64(ts.matRows(coll_type), r) && vs.extractInt64(ts.matCols(coll_type), c) && r > 1 && c > 1){
            error(ast.getSelection(coll), "Ranged for loop requires a vector or scalar, not a 2D matrix");
        }
    }
    const TypeIndex elem_type = ts.blockEType(coll_type);

    increaseLexicalDepth();
    if(var_id != nullptr){
        if(Symbol* sym = ast.getSym(var_id)){
            sym->type = elem_type;
            sym->value = ValueSystem::UNKNOWN;
        }
        ast.setInferredType(var_id, elem_type);
    }
    if(body != nullptr) typeStmt(body);
    decreaseLexicalDepth();
}

void Compiler::typeDefiniteIntegral(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DEFINITE_INTEGRAL);
    ParseNode var = ast.arg<0>(pn);
    ParseNode tf = ast.arg<1>(pn);
    ParseNode t0 = ast.arg<2>(pn);
    ParseNode kernel = ast.arg<3>(pn);

    if(tf != nullptr) typeExprTop(tf);
    if(t0 != nullptr) typeExprTop(t0);

    auto checkBound = [&](ParseNode b) -> bool {
        if(b == nullptr) return true;
        const TypeIndex bt = ast.getInferredType(b);
        const TypeKindIndex bk = ts.getTypeKindIndex(bt);
        if(bk == TKI_Unknown) return true;
        if(bk != TKI_Scalar){
            std::string err = "Integral bound must be scalar, not type \"";
            ts.writeType(bt, err);
            err += '"';
            error(ast.getSelection(b), err);
            return false;
        }
        if(ts.isSymbolic(bt)){
            error(ast.getSelection(b), "Symbolic integration is not yet implemented");
            return false;
        }
        return true;
    };
    const bool bounds_ok = checkBound(tf) & checkBound(t0);

    if(var != nullptr){
        if(Symbol* sym = ast.getSym(var)){
            sym->type = TypeSystem::FLOAT;
            sym->value = ValueSystem::UNKNOWN;
        }
        ast.setInferredType(var, TypeSystem::FLOAT);
    }

    increaseLexicalDepth();
    if(kernel != nullptr) typeExprTop(kernel);
    decreaseLexicalDepth();

    if(!bounds_ok || kernel == nullptr){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
        return;
    }

    const TypeIndex kt = ast.getInferredType(kernel);
    const TypeKindIndex kk = ts.getTypeKindIndex(kt);
    if(kk == TKI_Unknown){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
    }else if(kk == TKI_Scalar){
        if(ts.isSymbolic(kt)){
            error(ast.getSelection(kernel), "Symbolic integration is not yet implemented");
            ast.setInferredType(pn, TypeSystem::UNKNOWN);
        }else{
            ast.setInferredType(pn, TypeSystem::FLOAT);
        }
    }else if(ts.isMatrix(kt)){
        if(ts.isSymbolic(ts.matEType(kt))){
            error(ast.getSelection(kernel), "Symbolic integration is not yet implemented");
            ast.setInferredType(pn, TypeSystem::UNKNOWN);
        }else{
            ast.setInferredType(pn, ts.matrix(TypeSystem::FLOAT, ts.matRows(kt), ts.matCols(kt)));
        }
    }else{
        std::string err = "Cannot integrate expression of type \"";
        ts.writeType(kt, err);
        err += '"';
        error(ast.getSelection(kernel), err);
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
    }
}

void Compiler::typeDerivative(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DERIVATIVE || ast.getOp(pn) == Code::OP_PARTIAL);
    ParseNode expr = ast.arg<0>(pn);
    ParseNode id = ast.arg<1>(pn);
    ParseNode val = ast.arg<2>(pn);

    TypeIndex var_type = TypeSystem::SYM_REAL;
    if(val != nullptr){
        typeExpr(val);
        var_type = ast.getInferredType(val);
    }

    const bool is_symbolic = (val == nullptr) || ts.isSymbolic(ts.blockEType(var_type));
    ValueIndex wrt_sym_val = ValueSystem::UNKNOWN;
    if(id != nullptr){
        if(Symbol* sym = ast.getSym(id)){
            sym->type = var_type;
            if(is_symbolic){
                const ValueIndex outer_val = (val != nullptr) ? getValue(val) : ValueSystem::UNKNOWN;
                wrt_sym_val = (outer_val != ValueSystem::UNKNOWN)
                    ? outer_val
                    : vs.createSymbol(ast.getSelection(id).str());
                sym->value = wrt_sym_val;
            }else{
                sym->value = ValueSystem::UNKNOWN;
            }
        }
        ast.setInferredType(id, var_type);
    }

    increaseLexicalDepth();
    if(expr != nullptr) typeExprTop(expr);
    decreaseLexicalDepth();

    const TypeIndex expr_type = (expr != nullptr) ? ast.getInferredType(expr) : TypeSystem::UNKNOWN;
    const TypeKindIndex expr_kind = ts.getTypeKindIndex(expr_type);
    const TypeKindIndex var_kind = ts.getTypeKindIndex(var_type);

    if(expr_kind == TKI_Unknown || var_kind == TKI_Unknown){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
    }else if(ts.isMatrix(expr_type) || ts.isMatrix(var_type)){
        const TypeIndex elem = ts.commonParent(ts.blockEType(expr_type), ts.blockEType(var_type));
        const ValueIndex m = ts.isMatrix(expr_type)
            ? (vs.isOne(ts.matRows(expr_type)) ? ts.matCols(expr_type) : ts.matRows(expr_type))
            : ValueSystem::ONE;
        const ValueIndex n = ts.isMatrix(var_type)
            ? (vs.isOne(ts.matRows(var_type)) ? ts.matCols(var_type) : ts.matRows(var_type))
            : ValueSystem::ONE;
        ast.setInferredType(pn, ts.matrix(elem != TypeSystem::ERROR ? elem : TypeSystem::REAL, m, n));
    }else{
        const TypeIndex res = ts.commonParent(expr_type, var_type);
        ast.setInferredType(pn, res != TypeSystem::ERROR ? res : expr_type);
    }

    if(is_symbolic && expr != nullptr && wrt_sym_val != ValueSystem::UNKNOWN){
        const ValueIndex ev = getValue(expr);
        if(ev != ValueSystem::UNKNOWN){
            const ValueIndex folded = vs.deriveSymbolic(ev, wrt_sym_val);
            if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
        }
    }
}

void Compiler::typeNorm(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_NORM || op == Code::OP_NORM_1 || op == Code::OP_NORM_INFTY || op == Code::OP_NORM_p);
    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    ast.setRationalConversionOption(pn, rat_opt);

    ParseNode target = (op == Code::OP_NORM_p) ? ast.lhs(pn) : ast.child(pn);
    if(target == nullptr) return;
    typeExpr(target);

    ValueIndex p_val = ValueSystem::UNKNOWN;
    if(op == Code::OP_NORM_p){
        ParseNode p_node = ast.rhs(pn);
        if(p_node != nullptr){
            typeExpr(p_node);
            p_val = getValue(p_node);
        }
    }

    const TypeIndex t = ast.getInferredType(target);
    if(ts.isMatrix(t)){
        int64_t r = 0, c = 0;
        if(vs.extractInt64(ts.matRows(t), r) && vs.extractInt64(ts.matCols(t), c) && r > 1 && c > 1){
            error(ast.getSelection(pn), "Norm is only defined for vectors and scalars, not matrices");
            return;
        }
    }
    const TypeIndex elem = ts.blockEType(t);
    if(op == Code::OP_NORM_1 || op == Code::OP_NORM_INFTY){
        ast.setInferredType(pn, elem);
    }else{
        const TypeIndex res = ts.unaryMathResultType(Code::OP_SQRT, elem, rsc().settings.getComplexSupportOption());
        ast.setInferredType(pn, res != TypeSystem::ERROR ? res : TypeSystem::REAL);
    }

    const ValueIndex tv = getValue(target);
    if(tv != ValueSystem::UNKNOWN && (op != Code::OP_NORM_p || p_val != ValueSystem::UNKNOWN)){
        const ValueIndex folded = vs.normMatrix(tv, op, p_val, rat_opt);
        if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
    }
}

void Compiler::typeSlice(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SLICE);
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        ParseNode arg = ast.arg(pn, i);
        if(arg == nullptr || ast.getOp(arg) == Code::OP_SLICE_ALL) continue;
        typeExpr(arg);
        const TypeIndex t = ast.getInferredType(arg);
        if(ts.getTypeKindIndex(t) != TKI_Unknown && !ts.isInteger(t)){
            std::string err_msg = "Slice index must be an integer, found type \"";
            ts.writeType(t, err_msg);
            err_msg += '"';
            error(ast.getSelection(arg), err_msg);
        }
    }
    ast.setInferredType(pn, TypeSystem::INT);
}

void Compiler::typeSubscriptAccess(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SUBSCRIPT_ACCESS);
    ParseNode target = ast.arg<0>(pn);
    if(target == nullptr) return;
    typeExpr(target);

    const size_t nsubs = ast.getNumArgs(pn) - 1;
    if(nsubs == 0 || nsubs > 2){
        error(ast.getSelection(pn), "Matrix subscript requires 1 or 2 indices");
        return;
    }

    bool any_slice = false;
    for(size_t i = 0; i < nsubs; i++){
        ParseNode sub = ast.arg(pn, i + 1);
        if(sub == nullptr) continue;
        typeExpr(sub);
        if(ast.getOp(sub) == Code::OP_SLICE){
            any_slice = true;
        }else{
            const TypeIndex st = ast.getInferredType(sub);
            if(ts.getTypeKindIndex(st) != TKI_Unknown && !ts.isInteger(st)){
                std::string err_msg = "Subscript index must be an integer, found type \"";
                ts.writeType(st, err_msg);
                err_msg += '"';
                error(ast.getSelection(sub), err_msg);
            }
        }
    }

    const TypeIndex target_type = ast.getInferredType(target);
    const TypeIndex elem_type = ts.blockEType(target_type);

    // Compile-time bounds check when target dimensions and subscript indices are known
    int64_t known_rows = -1, known_cols = -1;
    if(ts.isMatrix(target_type)){
        if(!vs.extractInt64(ts.matRows(target_type), known_rows)) known_rows = -1;
        if(!vs.extractInt64(ts.matCols(target_type), known_cols)) known_cols = -1;
    }else if(ts.getTypeKindIndex(target_type) == TKI_Scalar){
        known_rows = 1;
        known_cols = 1;
    }
    auto checkStaticIndex = [&](ParseNode sub, int64_t dim) {
        if(dim < 0 || sub == nullptr || ast.getOp(sub) == Code::OP_SLICE) return;
        int64_t idx = 0;
        if(!vs.extractInt64(getValue(sub), idx)) return;
        if(idx < 0) idx += dim;
        if(idx < 0 || idx >= dim)
            error(ast.getSelection(sub), "Subscript index out of range");
    };
    if(nsubs == 1){
        if(known_rows == 1 && known_cols >= 0) checkStaticIndex(ast.arg<1>(pn), known_cols);
        else if(known_cols == 1 && known_rows >= 0) checkStaticIndex(ast.arg<1>(pn), known_rows);
    }else if(nsubs == 2){
        checkStaticIndex(ast.arg<1>(pn), known_rows);
        checkStaticIndex(ast.arg<2>(pn), known_cols);
    }

    auto isFullSlice = [&](ParseNode sub) noexcept {
        return ast.getOp(sub) == Code::OP_SLICE &&
               ast.getNumArgs(sub) == 1 &&
               ast.getOp(ast.arg<0>(sub)) == Code::OP_SLICE_ALL;
    };
    const ValueIndex target_r = ts.isMatrix(target_type) ? ts.matRows(target_type)
        : (ts.getTypeKindIndex(target_type) == TKI_Scalar ? ValueSystem::ONE : ValueSystem::UNKNOWN);
    const ValueIndex target_c = ts.isMatrix(target_type) ? ts.matCols(target_type)
        : (ts.getTypeKindIndex(target_type) == TKI_Scalar ? ValueSystem::ONE : ValueSystem::UNKNOWN);

    if(!any_slice){
        ast.setInferredType(pn, elem_type);
    }else if(nsubs == 1){
        const ValueIndex slice_len = isFullSlice(ast.arg<1>(pn))
            ? (vs.isOne(target_r) ? target_c : target_r)
            : ValueSystem::UNKNOWN;
        if(vs.isOne(target_r)) ast.setInferredType(pn, ts.matrix(elem_type, ValueSystem::ONE, slice_len));
        else if(vs.isOne(target_c)) ast.setInferredType(pn, ts.matrix(elem_type, slice_len, ValueSystem::ONE));
        else ast.setInferredType(pn, ts.matrix(elem_type, ValueSystem::UNKNOWN, ValueSystem::UNKNOWN));
    }else{
        ParseNode s0 = ast.arg<1>(pn);
        ParseNode s1 = ast.arg<2>(pn);
        const ValueIndex out_r = (ast.getOp(s0) == Code::OP_SLICE)
            ? (isFullSlice(s0) ? target_r : ValueSystem::UNKNOWN)
            : ValueSystem::ONE;
        const ValueIndex out_c = (ast.getOp(s1) == Code::OP_SLICE)
            ? (isFullSlice(s1) ? target_c : ValueSystem::UNKNOWN)
            : ValueSystem::ONE;
        ast.setInferredType(pn, ts.matrix(elem_type, out_r, out_c));
    }
}

void Compiler::typeString(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_STRING);
    ast.setInferredType(pn, TypeSystem::STRING);

    Typeset::Selection sel = ast.getSelection(pn);
    ValueIndex val;
    if(sel.isTextSelection()){
        const std::string_view strview = sel.strView();
        const std::string_view woutquotes = strview.substr(1, strview.size()-2);
        val = vs.createString(woutquotes);
    }else{
        const std::string str = sel.str();
        const std::string_view woutquotes(&str[1], str.size()-2);
        val = vs.createString(woutquotes);
    }

    makeValue(pn, val);
}

void Compiler::typeHat(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ACCENT_HAT);
    ParseNode child = ast.child(pn);
    if(child == nullptr) return;
    typeExpr(child);

    const TypeIndex ct = ast.getInferredType(child);
    if(ct == TypeSystem::UNKNOWN){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
        return;
    }
    if(!ts.isMatrix(ct)){
        std::string err = "Hat operator requires a 3D or 6D vector, not type \"";
        ts.writeType(ct, err);
        err += '"';
        error(ast.getSelection(child), err);
        return;
    }

    int64_t r = 0, c = 0;
    if(vs.extractInt64(ts.matRows(ct), r) && vs.extractInt64(ts.matCols(ct), c)){
        const int64_t len = r * c;
        if((r == 1 || c == 1) && len == 3){
            ast.setInferredType(pn, ts.matrix(ts.matEType(ct), vs.createInt64(3), vs.createInt64(3)));
            return;
        }
        if((r == 1 || c == 1) && len == 6){
            ast.setInferredType(pn, ts.matrix(ts.matEType(ct), vs.createInt64(4), vs.createInt64(4)));
            return;
        }
        error(ast.getSelection(child), "Hat operator requires a 3D or 6D vector");
        return;
    }
    ast.setInferredType(pn, ts.matrix(ts.matEType(ct), ValueSystem::UNKNOWN, ValueSystem::UNKNOWN));
}

void Compiler::typeVee(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_BIJECTIVE_MAPPING);
    ParseNode child = ast.child(pn);
    if(child == nullptr) return;
    typeExpr(child);

    const TypeIndex ct = ast.getInferredType(child);
    if(ct == TypeSystem::UNKNOWN){
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
        return;
    }
    if(!ts.isMatrix(ct)){
        std::string err = "Inverse hat (vee) operator requires a 3×3 or 4×4 matrix, not type \"";
        ts.writeType(ct, err);
        err += '"';
        error(ast.getSelection(child), err);
        return;
    }

    int64_t r = 0, c = 0;
    if(vs.extractInt64(ts.matRows(ct), r) && vs.extractInt64(ts.matCols(ct), c)){
        if(r == 3 && c == 3){
            ast.setInferredType(pn, ts.matrix(ts.matEType(ct), vs.createInt64(3), ValueSystem::ONE));
            return;
        }
        if(r == 4 && c == 4){
            ast.setInferredType(pn, ts.matrix(ts.matEType(ct), vs.createInt64(6), ValueSystem::ONE));
            return;
        }
        error(ast.getSelection(child), "Inverse hat (vee) operator requires a 3×3 or 4×4 matrix");
        return;
    }
    ast.setInferredType(pn, ts.matrix(ts.matEType(ct), ValueSystem::UNKNOWN, ValueSystem::ONE));
}

void Compiler::typeUnitVector(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNIT_VECTOR_AUTOSIZE);
    ast.setInferredType(pn, ts.matrix(TypeSystem::INT, ValueSystem::AUTODIM, ValueSystem::AUTODIM));
    request_refinement = true;
}

void Compiler::typeUnitVectorExplicit(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNIT_VECTOR);
    ParseNode elem = ast.arg<0>(pn);
    ParseNode r_node = ast.arg<1>(pn);
    ParseNode c_node = ast.arg<2>(pn);
    if(elem != nullptr) typeExprTop(elem);
    if(r_node != nullptr) typeExprTop(r_node);
    if(c_node != nullptr) typeExprTop(c_node);

    const ValueIndex r_val = (r_node != nullptr) ? getValue(r_node) : ValueSystem::UNKNOWN;
    const ValueIndex c_val = (c_node != nullptr) ? getValue(c_node) : ValueSystem::UNKNOWN;
    const ValueIndex e_val = (elem != nullptr) ? getValue(elem) : ValueSystem::UNKNOWN;

    int64_t r = 0, c = 0, idx = 0;
    const bool has_r = (r_val != ValueSystem::UNKNOWN) && vs.extractInt64(r_val, r);
    const bool has_c = (c_val != ValueSystem::UNKNOWN) && vs.extractInt64(c_val, c);
    if(has_r && r <= 0){ error(ast.getSelection(r_node), "Matrix row count must be positive"); return; }
    if(has_c && c <= 0){ error(ast.getSelection(c_node), "Matrix column count must be positive"); return; }
    if(has_r && has_c && r != 1 && c != 1){
        error(ast.getSelection(pn), "Unit vector must be a row or column vector");
        return;
    }

    ast.setInferredType(pn, ts.matrix(TypeSystem::INT, r_val, c_val));

    if(has_r && has_c && e_val != ValueSystem::UNKNOWN && vs.extractInt64(e_val, idx)){
        const int64_t len = r * c;
        if(idx < 0 || idx >= len){
            error(ast.getSelection(elem), "Unit vector index out of range");
            return;
        }
        std::vector<ValueIndex> elems(static_cast<size_t>(len), vs.createInt64(0));
        elems[static_cast<size_t>(idx)] = ValueSystem::ONE;
        makeValue(pn, vs.createMatrix(static_cast<size_t>(r), static_cast<size_t>(c), std::move(elems)));
    }
}

TypeIndex Compiler::typeTypeSpecifier(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IN);
    TypeIndex type = typeTypeSpec(ast.rhs(pn));
    ParseNode id = ast.lhs(pn);
    if(ast.getOp(id) != Code::OP_IDENTIFIER) return type;
    if(Symbol* sym = ast.getSym(id)) sym->type = type;
    ast.setInferredType(id, type);
    ast.setInferredType(pn, type);  // Set type specifier as well for convenience

    return type;
}

void Compiler::typeCall(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CALL);

    ParseNode called = ast.arg<0>(pn);
    if(called == nullptr) return;

    typeExpr(called);
    const TypeIndex called_type = ast.getInferredType(called);
    switch(ts.getTypeKindIndex(called_type)){
        case TKI_Class: typeClassConstructorCall(pn, called_type); break;
        case TKI_DenseMatrix:
        case TKI_Scalar:
        case TKI_SparseMatrix:
        case TKI_SymMatrix:
            if(ast.getNumArgs(pn) == 2 && ast.getNumPositionalArgs(pn) == 1){
                ParseNode rhs = ast.arg<1>(pn);
                typeExpr(rhs);
                typeImplicitMultBinary(pn, called, rhs);
                break;
            }
            {
                std::string err_msg = "call not implemented for type \"";
                ts.writeType(called_type, err_msg);
                err_msg += '"';
                error(ast.getSelection(called), err_msg);
            }
            break;
        case TKI_Function: typeFunctionCall(pn, called_type); break;
        case TKI_FunctionSet: typeFunctionSetCall(pn, called_type); break;
        case TKI_Unknown:
            for(size_t i = 1; i < ast.getNumArgs(pn); i++){
                ParseNode arg = ast.arg(pn, i);
                typeExpr(ast.getOp(arg) == Code::OP_EQUAL ? ast.rhs(arg) : arg);
            }
            break;

        default:
            std::string err_msg = "call not implemented for type \"";
            ts.writeType(called_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(called), err_msg);
            // EVENTUALLY: this should use lifted source for selection
    }
}

void Compiler::typeSingleCharMultProxy(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SINGLE_CHAR_MULT_PROXY);
    ParseNode mult = ast.getNodeRef(pn);
    if(mult == nullptr) return;
    typeExpr(mult);
    ast.setInferredType(pn, ast.getInferredType(mult));
    ast.setSimplification(pn, ast.getSimplification(mult));
}

void Compiler::typeImplicitMultBinary(ParseNode pn, ParseNode lhs, ParseNode rhs) {
    const TypeIndex lhs_type = ast.getInferredType(lhs);
    const TypeIndex rhs_type = ast.getInferredType(rhs);
    ts.resetError();
    const TypeIndex res_type = ts.mulResultType(lhs_type, rhs_type);
    if(res_type == TypeSystem::ERROR){
        error(ast.getSelection(pn), ts.errorMessage());
        ast.setInferredType(pn, TypeSystem::UNKNOWN);
        return;
    }
    ast.setInferredType(pn, res_type);

    const RationalConversionOption rat_opt = rsc().settings.getRationalConversionOption();
    const ValueIndex lv = getValue(lhs);
    const ValueIndex rv = getValue(rhs);
    if(ts.getTypeKindIndex(res_type) == TKI_Scalar &&
       lv != ValueSystem::UNKNOWN && rv != ValueSystem::UNKNOWN){
        ValueIndex vals[2] = {lv, rv};
        makeValue(pn, vs.mulScalars(vals, rat_opt));
    }
}

static ParseNode cloneSpineWithCall(
        Code::ParseTree& ast, ParseNode post, ParseNode lhs, ParseNode& out_call) {
    if(ast.getOp(post) == Code::OP_GROUP_PAREN){
        ParseNode inner_arg = ast.child(post);
        Typeset::Selection sel(ast.getLeft(lhs), ast.getRight(post));
        out_call = ast.addNode<2>(Code::OP_CALL, sel, {lhs, inner_arg});
        ast.setNumPositionalArgs(out_call, 1);
        return out_call;
    }

    const size_t nargs = ast.getNumArgs(post);
    assert(nargs >= 1);
    ParseNode new_child0 = cloneSpineWithCall(ast, ast.arg<0>(post), lhs, out_call);
    ast.prepareNary();
    ast.addNaryChild(new_child0);
    for(size_t i = 1; i < nargs; i++) ast.addNaryChild(ast.arg(post, i));
    return ast.finishNary(ast.getOp(post), Typeset::Selection(ast.getLeft(lhs), ast.getRight(post)));
}

void Compiler::typeAmbiguousParenthetical(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_AMBIGUOUS_PARENTHETICAL);

    ParseNode lhs = ast.arg<0>(pn);
    ParseNode post = ast.arg<1>(pn);
    if(lhs == nullptr || post == nullptr) return;

    typeExpr(lhs);
    const TypeIndex lhs_type = ast.getInferredType(lhs);
    const TypeKindIndex lhs_kind = ts.getTypeKindIndex(lhs_type);

    if(lhs_kind == TKI_Function || lhs_kind == TKI_FunctionSet || lhs_kind == TKI_Class){
        ParseNode call_node = nullptr;
        ParseNode resolved = cloneSpineWithCall(ast, post, lhs, call_node);
        typeExpr(resolved);
        ast.setNodeRef(pn, resolved);
        ast.setInferredType(pn, ast.getInferredType(resolved));
        ast.setSimplification(pn, ast.getSimplification(resolved));
        return;
    }

    typeExpr(post);
    ParseNode mult = ast.addNode<2>(Code::OP_IMPLICIT_MULTIPLY, ast.getSelection(pn), {lhs, post});
    mult->flag = 0;
    ast.setRationalConversionOption(mult, rsc().settings.getRationalConversionOption());
    typeImplicitMultBinary(mult, lhs, post);
    ast.setNodeRef(pn, mult);
    ast.setInferredType(pn, ast.getInferredType(mult));
    ast.setSimplification(pn, ast.getSimplification(mult));
}

void Compiler::typeClassConstructorCall(ParseNode pn, TypeIndex class_index) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    assert(ast.getInferredType(ast.arg<0>(pn)) == class_index);
    assert(ts.getTypeKindIndex(class_index) == TKI_Class);

    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 1; i < nargs; i++){
        ParseNode arg = ast.arg(pn, i);
        typeExpr(arg);
        // EVENTUALLY: check against constructors
    }

    ast.setInferredType(pn, ts.createObject(class_index));
}

void Compiler::typeFunctionCall(ParseNode pn, TypeIndex fn_index) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    assert(ast.getInferredType(ast.arg<0>(pn)) == fn_index);
    assert(ts.getTypeKindIndex(fn_index) == TKI_Function);

    bool was_pending = false;
    typeSingleFunctionCall(pn, fn_index, /*type_args=*/true, /*allow_pending_recursion=*/false, was_pending);
}

void Compiler::typeFunctionSetCall(ParseNode pn, TypeIndex fn_set) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    assert(ast.getInferredType(ast.arg<0>(pn)) == fn_set);
    assert(ts.getTypeKindIndex(fn_set) == TKI_FunctionSet);

    const size_t nargs = ast.getNumArgs(pn) - 1;
    const size_t nposargs = ast.getNumPositionalArgs(pn);
    for(size_t i = 0; i < nposargs; i++) typeExpr(ast.arg(pn, i + 1));
    for(size_t i = nposargs; i < nargs; i++) typeExpr(ast.rhs(ast.arg(pn, i + 1)));

    const size_t nfuncs = ts.getFunctionSetSize(fn_set);
    TypeIndex result_type = TypeSystem::INVALID;
    bool any_pending = false;
    ParseNode pending_fn = nullptr;

    for(size_t i = 0; i < nfuncs; i++){
        const TypeIndex cand = ts.getFunctionSetElement(fn_set, i);
        bool was_pending = false;
        const TypeIndex cand_ret = typeSingleFunctionCall(
            pn, cand, /*type_args=*/false, /*allow_pending_recursion=*/true, was_pending);
        if(was_pending){
            any_pending = true;
            if(!pending_fn) pending_fn = ts.getFuncNode(cand);
            continue;
        }
        if(cand_ret == TypeSystem::INVALID) continue;
        if(result_type == TypeSystem::INVALID){
            result_type = cand_ret;
        }else{
            ts.resetError();
            result_type = ts.commonParent(result_type, cand_ret);
            if(result_type == TypeSystem::ERROR){
                error(ast.getSelection(pn), ts.errorMessage());
                result_type = TypeSystem::UNKNOWN;
            }
        }
    }

    if(result_type == TypeSystem::INVALID){
        if(any_pending && pending_fn)
            error(ast.getSelection(pending_fn), "Recursive function requires return type specifier");
        result_type = TypeSystem::UNKNOWN;
    }

    ast.setInferredType(pn, result_type);
}

TypeIndex Compiler::typeSingleFunctionCall(
        ParseNode pn, TypeIndex fn_index, bool type_args,
        bool allow_pending_recursion, bool& was_pending) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    assert(ts.getTypeKindIndex(fn_index) == TKI_Function);
    was_pending = false;

    bool had_error = false;

    ParseNode fn = ts.getFuncNode(fn_index);
    ParseNode fn_id = (ast.getOp(fn) == Code::OP_ALGORITHM) ? ast.algName(fn) : fn;
    ParseNode params = ast.paramList(fn);

    const bool invoked_before_definition = (ts.getReturnType(fn_index) == TypeSystem::ALG_NOT_COMPILED);
    if(invoked_before_definition && ast.getOp(fn) == Code::OP_ALGORITHM) typeAlgorithmStmt(fn);

    const size_t nref = ts.getNumRefCap(fn_index);
    const size_t nval = ts.getNumValCap(fn_index);
    const size_t nparams = ast.getNumArgs(params);
    const size_t ntypes = nref + nval + nparams;  // Total number of types used to invoke the function

    const size_t nargs = ast.getNumArgs(pn) - 1;
    const size_t nposargs = ast.getNumPositionalArgs(pn);  // Positional arguments
    const size_t nkeyargs = nargs - nposargs;  // Keyword arguments

    if(nargs > nparams){
        std::string err_msg = "Algorithm \"";
        err_msg += ast.getSelection(fn_id).str();
        err_msg += "\" has ";
        switch (nparams) {
            case 0: err_msg += "no parameters"; break;
            case 1: err_msg += "1 parameter"; break;
            default: KiCAS2::write_native_int(err_msg, nparams); err_msg += " parameters"; break;
        }
        err_msg += ", but was called with ";
        KiCAS2::write_native_int(err_msg, nargs);
        err_msg += " argument";
        if(nargs > 1) err_msg += 's';
        error(ast.getSelection(pn), err_msg);
        return TypeSystem::INVALID;
    }

    FuncInvocation invocation;
    invocation.typer = this;
    invocation.fn = fn_index;
    invocation.arg_start = fn_invocation_arg_types.size();

    fn_invocation_arg_types.insert(fn_invocation_arg_types.end(), ntypes, TypeSystem::INVALID);

    // Set default arguments
    for(size_t i = 0; i < nparams; i++){
        ParseNode param = ast.arg(params, i);
        if(ast.getOp(param) != Code::OP_EQUAL) continue;
        fn_invocation_arg_types[invocation.arg_start + i] = ast.getInferredType(ast.arg<1>(param));
    }

    // Set value captures
    for(size_t i = 0; i < nval; i++)
        fn_invocation_arg_types[invocation.arg_start+nparams+i] = ts.getValCapType(fn_index, i);

    // Set reference captures
    for(size_t i = 0; i < nref; i++)
        fn_invocation_arg_types[invocation.arg_start+nparams+nval+i] = ts.getRefCapType(fn_index, i);

    // Overwrite supplied positional args
    for(size_t i = 0; i < nposargs; i++){
        ParseNode arg = ast.arg(pn, i+1);
        if(type_args) typeExpr(arg);
        const TypeIndex arg_type = ast.getInferredType(arg);
        fn_invocation_arg_types[invocation.arg_start+i] = arg_type;

        // Type check argument against type specifier
        ParseNode param = ast.arg(params, i);
        if(ast.getOp(param) == Code::OP_EQUAL) param = ast.arg<0>(param);
        if(ast.getOp(param) != Code::OP_IN) continue;

        const TypeIndex specified_type = ast.getInferredType(param);
        if(ts.isSubtype(arg_type, specified_type)) continue;

        std::string err_msg = "Argument type \"";
        ts.writeType(arg_type, err_msg);
        err_msg += "\" is not compliant with parameter type specifier \"";
        ts.writeType(specified_type, err_msg);
        err_msg += '"';
        error(ast.getSelection(arg), err_msg);
        had_error = true;
    }

    // Overwrite supplied keyword args
    for(size_t i = 0; i < nkeyargs; i++){
        ParseNode arg = ast.arg(pn, i+nposargs+1);
        assert(ast.getOp(arg) == Code::OP_EQUAL);

        ParseNode name = ast.lhs(arg);
        const Typeset::Selection& keyword = ast.getSelection(name);
        ParseNode val = ast.rhs(arg);

        if(type_args) typeExpr(val);
        const TypeIndex arg_type = ast.getInferredType(val);

        // For the best asymptotic cost, we would intern parameter names the first time a function
        // is called with keyword arguments, and then lookup keyword arguments with a dictionary
        // (fn, param_name) => param_index.
        //
        // Since we expect the number of parameters will be low, we use linear search instead.

        for(size_t j = 0; j < nposargs; j++){
            ParseNode id = ast.arg(params, j);
            ParseNode type_specifier = nullptr;
            if(ast.getOp(id) == Code::OP_EQUAL) id = ast.arg<0>(id);
            if(ast.getOp(id) == Code::OP_IN) id = ast.arg<0>(id);

            if(ast.getSelection(id) != keyword) continue;
            error(ast.getSelection(arg), '"' + keyword.str() + "\" is already set as a positional argument");
            had_error = true;
        }

        for(size_t j = 0; j < i; j++){
            ParseNode kwarg = ast.arg(pn, j+nposargs+1);
            if(ast.getSelection(ast.lhs(kwarg)) != keyword) continue;
            error(ast.getSelection(arg), '"' + keyword.str() + "\" is already set as a keyword argument");
            had_error = true;
        }

        bool found = false;
        for(size_t j = nposargs; (j < nparams) && !found; j++){
            ParseNode id = ast.arg(params, j);
            ParseNode type_specifier = nullptr;
            if(ast.getOp(id) == Code::OP_EQUAL) id = ast.arg<0>(id);
            if(ast.getOp(id) == Code::OP_IN){
                type_specifier = id;
                id = ast.arg<0>(id);
            }

            if(ast.getSelection(id) != keyword) continue;
            found = true;

            if(Symbol* sym = ast.getSym(id)){
                if(is_specialising_fn){ /* EVENTUALLY: what does code model do when use here is specialised? */ }
                else rsc().symbol_table.resolveKeywordReference(name, sym, ast.getKeywordArgIndex(arg));
                    // EVENTUALLY: does this account for multiple possible functions invoked?
            }

            fn_invocation_arg_types[invocation.arg_start + j] = arg_type;

            if(type_specifier == nullptr){
                ast.setInferredType(name, arg_type);
                continue;
            }
            const TypeIndex specified_type = ast.getInferredType(type_specifier);
            ast.setInferredType(name, specified_type);
            if(ts.isSubtype(arg_type, specified_type)) continue;

            std::string err_msg = "Argument type \"";
            ts.writeType(arg_type, err_msg);
            err_msg += "\" is not compliant with parameter type specifier \"";
            ts.writeType(specified_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(val), err_msg);

            had_error = true;
        }

        if(found) continue;

        const std::string fn_name = ast.getSelection(fn_id).str();

        error(
            keyword,
            "Supplied keyword \"" + keyword.str() + "\" is not a parameter of function \"" + fn_name + '"');
        had_error = true;
    }

    if(had_error){
        fn_invocation_arg_types.resize(invocation.arg_start);
        return TypeSystem::INVALID;
    }

    for(size_t i = 0; i < nparams; i++){
        if(fn_invocation_arg_types[invocation.arg_start + i] != TypeSystem::INVALID) continue;
        ParseNode param = ast.arg(params, i);
        const std::string param_name = ast.getSelection(param).str();
        const std::string fn_name = ast.getSelection(fn_id).str();

        error(
            ast.getSelection(pn),
            "Parameter \"" + param_name + "\" of function \"" + fn_name + "\" is not set by call");
        fn_invocation_arg_types.resize(invocation.arg_start);
        return TypeSystem::INVALID;
    }

    ParseNode invoked_fn = invoke(invocation, false, allow_pending_recursion, &was_pending);
    const TypeIndex invoked_fn_type = ast.getInferredType(invoked_fn);
    const TypeIndex ret = ts.getReturnType(invoked_fn_type);
    if(type_args){
        ast.setInferredType(pn, ret);
        ast.setInferredType(ast.arg<0>(pn), invoked_fn_type);  // Cache the function for future use
    }
    return ret;
}

void Compiler::typeAccess(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SCOPE_ACCESS);

    ParseNode lhs = ast.lhs(pn);
    if(lhs == nullptr) return;
    typeExpr(lhs);

    ParseNode rhs = ast.rhs(pn);
    if(rhs == nullptr || ast.getOp(rhs) != Code::OP_ACCESSED_VAR) return;
    TypeIndex lhs_type = ast.getInferredType(lhs);

    switch(ts.getTypeKindIndex(lhs_type)){
        case TKI_Module: typeModuleAccess(pn); break;
        case TKI_Object: typeObjectAccess(pn, rhs, lhs_type); break;
        case TKI_Class:  // Static member lookup

        default:
            std::string err_msg = "field access not implemented for type \"";
            ts.writeType(lhs_type, err_msg);
            err_msg += '"';
            error(ast.getSelection(lhs), err_msg);
            // EVENTUALLY: this should use lifted source for selection
    }
}

void Compiler::typeModuleAccess(ParseNode pn) {
    assert(ts.getTypeKindIndex(ast.getInferredType(ast.lhs(pn))) == TKI_Module);

    ParseNode rhs = ast.rhs(pn);
    TypeIndex imported_type = TypeSystem::UNKNOWN;
    ValueIndex imported_val = ValueSystem::UNKNOWN;
    if(Symbol* sym = ast.getSym(rhs)){
        importSymbolTypeAndValue(sym->getOriginalSymbol(), imported_type, imported_val);
    }

    ast.setInferredType(pn, imported_type);
    ast.setInferredType(rhs, imported_type);
    if(imported_val != ValueSystem::UNKNOWN) makeValue(pn, imported_val);
}

void Compiler::typeObjectAccess(ParseNode pn, ParseNode field, TypeIndex obj_index) {
    assert(ast.getOp(pn) == Code::OP_SCOPE_ACCESS);
    assert(ast.rhs(pn) == field);
    assert(ast.getInferredType(ast.lhs(pn)) == obj_index);
    assert(ts.getTypeKindIndex(obj_index) == TKI_Object);

    size_t class_ptr = ts.getObjectClassPtr(obj_index);
    auto& tbl = rsc().symbol_table;
    const auto& map = tbl.class_member_map;

    const Typeset::Selection& sel = ast.getSelection(field);
    const std::string str = sel.str();
    const auto lookup = map.find({class_ptr, str});
    if(lookup == map.cend()){
        std::string err_msg = "Field \"";
        err_msg += str;
        err_msg += "\" does not exist on class \"";
        err_msg += tbl.getSel(class_ptr).str();
        err_msg += '"';
        error(sel, err_msg);
        return;
    }

    const Code::MemberInfoIndex member_info_index = lookup->second;
    const auto& member_info = tbl.class_members[member_info_index];
    if(member_info.visibility == Code::MemberVisibility::PRIVATE){
        std::string err_msg = "Field \"";
        err_msg += str;
        err_msg += "\" is a private member of class \"";
        err_msg += tbl.getSel(class_ptr).str();
        err_msg += '"';
        error(sel, err_msg);
        return;
    }

    Symbol* member_sym = tbl.symbols[member_info.sym_index];
    if(is_specialising_fn){ /* EVENTUALLY: how does code model account for this? */ }
    else tbl.resolveMemberReference(field, member_sym, ast.getKeywordArgIndex(pn));

    TypeIndex type = member_sym->type;
    ast.setInferredType(pn, type);
    ast.setInferredType(field, type);
}

void Compiler::refine(ParseNode pn, ValueIndex rows, ValueIndex cols){
    if(pn == nullptr) return;
    switch(ast.getOp(pn)){
        case Code::OP_ADDITION: {
            ValueIndex prop_r = rows, prop_c = cols;
            const TypeIndex t = ast.getInferredType(pn);
            if(ts.isMatrix(t)){
                if(prop_r == ValueSystem::AUTODIM) prop_r = ts.matRows(t);
                if(prop_c == ValueSystem::AUTODIM) prop_c = ts.matCols(t);
            }
            for(size_t i = 0; i < ast.getNumArgs(pn); i++) refine(ast.arg(pn, i), prop_r, prop_c);
            refreshAfterRefine(pn);
            return;
        }

        case Code::OP_DIVIDE:
        case Code::OP_FORWARDSLASH:
        case Code::OP_FRACTION:
            refine(ast.lhs(pn), rows, cols);
            refine(ast.rhs(pn), ValueSystem::AUTODIM, ValueSystem::AUTODIM);
            refreshAfterRefine(pn);
            return;

        case Code::OP_GROUP_BRACKET:
        case Code::OP_GROUP_PAREN:
            refine(ast.child(pn), rows, cols);
            refreshAfterRefine(pn);
            return;

        case Code::OP_IDENTITY_AUTOSIZE:{
            TypeIndex type_index = ast.getInferredType(pn);
            ts.setMatRows(type_index, rows);
            ts.setMatCols(type_index, cols);
            int64_t r = 0, c = 0;
            if(vs.extractInt64(rows, r) && vs.extractInt64(cols, c) && r >= 0 && c >= 0)
                makeValue(pn, vs.createIdentityMatrix(static_cast<size_t>(r), static_cast<size_t>(c)));
            return;
        }

        case Code::OP_INTEGER_LITERAL:{
            const Typeset::Selection& sel = ast.getSelection(pn);
            if(!sel.isTextSelection()
                || (sel.right.index - sel.left.index != 1)
                || (sel.left.charRight() != '0' && sel.left.charRight() != '1')) return;
            if(vs.isEqual(rows, ValueSystem::ONE) && vs.isEqual(cols, ValueSystem::ONE)){
                ast.setInferredType(pn, TypeSystem::INT);
            }else{
                ast.setInferredType(pn, ts.matrix(TypeSystem::INT, rows, cols));
                rsc().deferred_formats.push_back({sel, SEM_NUMBERBOLD});
                int64_t r = 0, c = 0;
                if(vs.extractInt64(rows, r) && vs.extractInt64(cols, c) && r >= 0 && c >= 0){
                    const size_t ur = static_cast<size_t>(r);
                    const size_t uc = static_cast<size_t>(c);
                    makeValue(pn, sel.left.charRight() == '0'
                        ? vs.createZeroMatrix(ur, uc)
                        : vs.createMatrix(ur, uc, std::vector<ValueIndex>(ur * uc, ValueSystem::ONE)));
                }
            }
            return;
        }

        case Code::OP_IMPLICIT_MULTIPLY:
        case Code::OP_MULTIPLICATION: {
            const size_t nargs = ast.getNumArgs(pn);
            for(size_t i = 0; i < nargs; i++){
                ParseNode child = ast.arg(pn, i);
                if(ts.isMatrix(ast.getInferredType(child))) refine(child, rows, cols);
                else refine(child, ValueSystem::AUTODIM, ValueSystem::AUTODIM);
            }
            refreshAfterRefine(pn);
            return;
        }

        case Code::OP_MATRIX: refineMatrixLiteral(pn, rows, cols); return;

        case Code::OP_POWER:
            if(ast.getOp(ast.rhs(pn)) == Code::OP_TRANSPOSE && ast.getNumArgs(ast.rhs(pn)) == 0){
                refine(ast.lhs(pn), cols, rows);
            }else{
                refine(ast.lhs(pn), rows, cols);
                refine(ast.rhs(pn), ValueSystem::AUTODIM, ValueSystem::AUTODIM);
            }
            refreshAfterRefine(pn);
            return;

        case Code::OP_SUBTRACTION:
            refine(ast.lhs(pn), rows, cols);
            refine(ast.rhs(pn), rows, cols);
            refreshAfterRefine(pn);
            return;

        case Code::OP_TRANSPOSE:
            if(ast.getNumArgs(pn) == 1){
                refine(ast.child(pn), cols, rows);
                refreshAfterRefine(pn);
            }
            return;

        case Code::OP_UNARY_MINUS:
            refine(ast.child(pn), rows, cols);
            refreshAfterRefine(pn);
            return;

        default: {
            const size_t nargs = ast.getNumArgs(pn);
            for(size_t i = 0; i < nargs; i++)
                refine(ast.arg(pn, i), ValueSystem::AUTODIM, ValueSystem::AUTODIM);
            refreshAfterRefine(pn);
            return;
        }
    }
}

void Compiler::refreshAfterRefine(ParseNode pn) {
    if(pn == nullptr) return;
    const Code::Op op = ast.getOp(pn);
    switch(op){
        case Code::OP_ADDITION: {
            const size_t nargs = ast.getNumArgs(pn);
            if(nargs < 2) return;
            const TypeIndex t = ast.getInferredType(pn);
            if(!ts.isMatrix(t)) return;
            TypeIndex refreshed = ast.getInferredType(ast.arg<0>(pn));
            for(size_t i = 1; i < nargs; i++)
                refreshed = ts.addResultType(refreshed, ast.getInferredType(ast.arg(pn, i)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
            ValueIndex acc = getValue(ast.arg<0>(pn));
            if(acc == ValueSystem::UNKNOWN) return;
            for(size_t i = 1; i < nargs; i++){
                const ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN) return;
                acc = vs.addMatrix(acc, v, rat_opt);
                if(acc == ValueSystem::UNKNOWN) return;
            }
            makeValue(pn, acc);
            return;
        }

        case Code::OP_APPROX:
        case Code::OP_NOT_APPROX: {
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex lv = getValue(ast.lhs(pn));
            const ValueIndex rv = getValue(ast.rhs(pn));
            if(lv == ValueSystem::UNKNOWN || rv == ValueSystem::UNKNOWN) return;
            const ValueIndex res = vs.compareApprox(lv, rv, op == Code::OP_APPROX);
            if(res != ValueSystem::UNKNOWN) makeValue(pn, res);
            return;
        }

        case Code::OP_COLS:
        case Code::OP_LENGTH:
        case Code::OP_ROWS: {
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const TypeIndex ct = ast.getInferredType(ast.child(pn));
            if(!ts.isMatrix(ct)) return;
            const ValueIndex r = ts.matRows(ct);
            const ValueIndex c = ts.matCols(ct);
            if(op == Code::OP_ROWS && vs.getType(r) == VT_CasNode) makeValue(pn, r);
            else if(op == Code::OP_COLS && vs.getType(c) == VT_CasNode) makeValue(pn, c);
            else if(op == Code::OP_LENGTH){
                int64_t ri = 0, ci = 0;
                if(vs.extractInt64(r, ri) && vs.extractInt64(c, ci) && (ri <= 1 || ci <= 1))
                    makeValue(pn, vs.createInt64(std::max(ri, ci)));
            }
            return;
        }

        case Code::OP_CROSS: {
            const size_t nargs = ast.getNumArgs(pn);
            if(nargs < 2 || !ts.isMatrix(ast.getInferredType(pn))) return;
            TypeIndex refreshed = ast.getInferredType(ast.arg<0>(pn));
            for(size_t i = 1; i < nargs; i++)
                refreshed = ts.crossResultType(refreshed, ast.getInferredType(ast.arg(pn, i)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
            ValueIndex acc = getValue(ast.arg<0>(pn));
            if(acc == ValueSystem::UNKNOWN) return;
            for(size_t i = 1; i < nargs; i++){
                const ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN) return;
                acc = vs.crossMatrix(acc, v, rat_opt);
                if(acc == ValueSystem::UNKNOWN) return;
            }
            makeValue(pn, acc);
            return;
        }

        case Code::OP_DIVIDE:
        case Code::OP_FORWARDSLASH:
        case Code::OP_FRACTION: {
            const TypeIndex t = ast.getInferredType(pn);
            if(!ts.isMatrix(t)) return;
            const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
            const TypeIndex refreshed = ts.divResultType(ast.getInferredType(ast.lhs(pn)), ast.getInferredType(ast.rhs(pn)), rat_opt);
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex lv = getValue(ast.lhs(pn));
            ValueIndex rv = getValue(ast.rhs(pn));
            if(lv == ValueSystem::UNKNOWN || rv == ValueSystem::UNKNOWN) return;
            if(vs.getType(rv) == VT_Matrix && vs.readMatrix(rv).rows == 1 && vs.readMatrix(rv).cols == 1)
                rv = vs.readMatrix(rv).elems[0];
            if(vs.getType(lv) == VT_Matrix && !vs.isNumericZero(rv)){
                const ValueIndex folded = vs.divMatrixScalar(lv, rv, rat_opt);
                if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
            }
            return;
        }

        case Code::OP_DOT: {
            const size_t nargs = ast.getNumArgs(pn);
            if(nargs < 2 || getValue(pn) != ValueSystem::UNKNOWN) return;
            const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
            ValueIndex acc = getValue(ast.arg<0>(pn));
            if(acc == ValueSystem::UNKNOWN) return;
            for(size_t i = 1; i < nargs; i++){
                const ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN) return;
                if(vs.getType(acc) == VT_Matrix && vs.getType(v) == VT_Matrix)
                    acc = vs.dotMatrix(acc, v, rat_opt);
                else if(vs.getType(acc) == VT_CasNode && vs.getType(v) == VT_CasNode)
                    acc = vs.mulScalar(acc, v, rat_opt);
                else return;
                if(acc == ValueSystem::UNKNOWN) return;
            }
            makeValue(pn, acc);
            return;
        }

        case Code::OP_EQUAL_TO:
        case Code::OP_NOT_EQUAL: {
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex lv = getValue(ast.lhs(pn));
            const ValueIndex rv = getValue(ast.rhs(pn));
            if(lv == ValueSystem::UNKNOWN || rv == ValueSystem::UNKNOWN) return;
            const ValueIndex res = vs.compareEquality(lv, rv, op == Code::OP_EQUAL_TO);
            if(res != ValueSystem::UNKNOWN) makeValue(pn, res);
            return;
        }

        case Code::OP_GROUP_BRACKET:
        case Code::OP_GROUP_PAREN: {
            ParseNode inner = ast.child(pn);
            if(inner == nullptr) return;
            ast.setInferredType(pn, ast.getInferredType(inner));
            ParseNode simp = ast.getSimplification(inner);
            ast.setSimplification(pn, simp != nullptr ? simp : inner);
            return;
        }

        case Code::OP_IMPLICIT_MULTIPLY:
        case Code::OP_MULTIPLICATION: {
            const size_t nargs = ast.getNumArgs(pn);
            if(nargs < 2 || !ts.isMatrix(ast.getInferredType(pn))) return;
            TypeIndex refreshed = ast.getInferredType(ast.arg<0>(pn));
            for(size_t i = 1; i < nargs; i++)
                refreshed = ts.mulResultType(refreshed, ast.getInferredType(ast.arg(pn, i)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
            ValueIndex acc = getValue(ast.arg<0>(pn));
            if(acc == ValueSystem::UNKNOWN) return;
            for(size_t i = 1; i < nargs; i++){
                const ValueIndex v = getValue(ast.arg(pn, i));
                if(v == ValueSystem::UNKNOWN) return;
                const ValueType at = vs.getType(acc);
                const ValueType vt = vs.getType(v);
                if(at == VT_Matrix && vt == VT_Matrix) acc = vs.mulMatrix(acc, v, rat_opt);
                else if(at == VT_CasNode && vt == VT_Matrix) acc = vs.mulScalarMatrix(acc, v, rat_opt);
                else if(at == VT_Matrix && vt == VT_CasNode) acc = vs.mulScalarMatrix(v, acc, rat_opt);
                else if(at == VT_CasNode && vt == VT_CasNode) acc = vs.mulScalar(acc, v, rat_opt);
                else return;
                if(acc == ValueSystem::UNKNOWN) return;
            }
            makeValue(pn, acc);
            return;
        }

        case Code::OP_POWER: {
            ParseNode lhs = ast.lhs(pn);
            ParseNode rhs = ast.rhs(pn);
            if(ast.getOp(rhs) == Code::OP_TRANSPOSE && ast.getNumArgs(rhs) == 0){
                const TypeIndex refreshed = ts.transposeResultType(ast.getInferredType(lhs));
                if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
                if(getValue(pn) != ValueSystem::UNKNOWN) return;
                const ValueIndex v = getValue(lhs);
                if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix) makeValue(pn, vs.transposeMatrix(v));
                return;
            }
            if(!ts.isMatrix(ast.getInferredType(lhs))) return;
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex lv = getValue(lhs);
            const ValueIndex rv = getValue(rhs);
            int64_t exp = 0;
            if(lv != ValueSystem::UNKNOWN && rv != ValueSystem::UNKNOWN &&
               vs.getType(lv) == VT_Matrix && vs.extractInt64(rv, exp)){
                const ValueIndex folded = vs.powerMatrix(lv, exp, ast.getMathRationalOption(pn));
                if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
            }
            return;
        }

        case Code::OP_PSEUDO_INVERSE: {
            const TypeIndex refreshed = ts.pseudoInverseResultType(ast.getInferredType(ast.child(pn)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex v = getValue(ast.child(pn));
            if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix){
                const ValueIndex folded = vs.pseudoInverseMatrix(v);
                if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
            }
            return;
        }

        case Code::OP_SUBTRACTION: {
            if(!ts.isMatrix(ast.getInferredType(pn))) return;
            const TypeIndex refreshed = ts.subResultType(ast.getInferredType(ast.lhs(pn)), ast.getInferredType(ast.rhs(pn)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex lv = getValue(ast.lhs(pn));
            const ValueIndex rv = getValue(ast.rhs(pn));
            if(lv == ValueSystem::UNKNOWN || rv == ValueSystem::UNKNOWN) return;
            const ValueIndex folded = vs.subMatrix(lv, rv, ast.getRationalConversionOption(pn));
            if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
            return;
        }

        case Code::OP_TRANSPOSE: {
            if(ast.getNumArgs(pn) != 1) return;
            const TypeIndex refreshed = ts.transposeResultType(ast.getInferredType(ast.child(pn)));
            if(refreshed != TypeSystem::ERROR) ast.setInferredType(pn, refreshed);
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex v = getValue(ast.child(pn));
            if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix) makeValue(pn, vs.transposeMatrix(v));
            return;
        }

        case Code::OP_UNARY_MINUS: {
            if(!ts.isMatrix(ast.getInferredType(pn))) return;
            ast.setInferredType(pn, ast.getInferredType(ast.child(pn)));
            if(getValue(pn) != ValueSystem::UNKNOWN) return;
            const ValueIndex v = getValue(ast.child(pn));
            if(v != ValueSystem::UNKNOWN && vs.getType(v) == VT_Matrix)
                makeValue(pn, vs.negMatrix(v, ast.getRationalConversionOption(pn)));
            return;
        }

        default: return;
    }
}

void Compiler::refineMatrixLiteral(ParseNode pn, ValueIndex rows, ValueIndex cols) {
    assert(ast.getOp(pn) == Code::OP_MATRIX);

    const size_t nrows = ast.matrixRows(pn);
    const size_t ncols = ast.matrixCols(pn);
    const size_t nargs = nrows * ncols;
    assert(nargs == ast.getNumArgs(pn));

    const size_t row_frame_start = ast.matrixRowFrame(pn);
    const size_t col_frame_start = ast.matrixColFrame(pn);
    ValueIndex* row_frame = row_dims.data() + row_frame_start;
    ValueIndex* col_frame = col_dims.data() + col_frame_start;

    TypeIndex propogated_type = ast.getInferredType(pn);
    if(!ts.isMatrix(propogated_type)) return;
    ValueIndex previous_rows = ts.matRows(propogated_type);
    ValueIndex previous_cols = ts.matCols(propogated_type);

    size_t flex_row = NONE;
    size_t flex_col = NONE;

    if(previous_rows == ValueSystem::AUTODIM){
        // Automatic dimension is sized to fit
        for(size_t i = 0; i < nrows; i++){
            ValueIndex block_rows = row_frame[i];
            if(block_rows == ValueSystem::AUTODIM){
                if(flex_row != NONE){
                    error(ast.getSelection(pn), "Automatic dimensions are ambiguous");
                    return;
                }
                flex_row = i;
            }else if(vs.getType(block_rows) == VT_DefaultDim){
                row_frame[i] = vs.dimDefaultValue(block_rows);
            }
        }
    }else if(vs.getType(previous_rows) == VT_DefaultDim){
        if(rows != ValueSystem::AUTODIM && !vs.isEqual(vs.dimDefaultValue(previous_rows), rows)){
            // A default value needs to be adjusted
            for(size_t i = 0; i < nrows; i++){
                ValueIndex block_rows = row_frame[i];
                if(vs.getType(block_rows) != VT_DefaultDim) continue;
                if(flex_row != NONE){
                    error(ast.getSelection(pn), "Automatic dimensions are ambiguous");
                    return;
                }
                flex_row = i;
            }
        }else{
            // Take defaults
            for(size_t i = 0; i < nrows; i++){
                ValueIndex block_rows = row_frame[i];
                if(vs.getType(block_rows) != VT_DefaultDim) continue;
                row_frame[i] = vs.dimDefaultValue(block_rows);
            }
            rows = vs.dimDefaultValue(previous_rows);
            ts.setMatRows(propogated_type, rows);
        }
    }

    if(flex_row != NONE){
        if(rows == ValueSystem::AUTODIM){
            if(row_frame[flex_row] == ValueSystem::AUTODIM){
                // No previous result - failure
                error(ast.getSelection(pn), "Failed to infer dimensions");
                return;
            }else{
                // Previous default is taken
                rows = vs.dimDefaultValue(previous_rows);
            }
        }

        ValueIndex flex_row_dims = rows;
        for(size_t i = 0; i < flex_row; i++) flex_row_dims = vs.subDim(flex_row_dims, row_frame[i]);
        for(size_t i = flex_row + 1; i < nrows; i++) flex_row_dims = vs.subDim(flex_row_dims, row_frame[i]);
        row_frame[flex_row] = flex_row_dims;

        ts.setMatRows(propogated_type, rows);
    }


    if(previous_cols == ValueSystem::AUTODIM){
        // Automatic dimension is sized to fit
        for(size_t i = 0; i < ncols; i++){
            ValueIndex block_cols = col_frame[i];
            if(block_cols == ValueSystem::AUTODIM){
                if(flex_col != NONE){
                    error(ast.getSelection(pn), "Automatic dimensions are ambiguous");
                    return;
                }
                flex_col = i;
            }else if(vs.getType(block_cols) == VT_DefaultDim){
                col_frame[i] = vs.dimDefaultValue(block_cols);
            }
        }
    }else if(vs.getType(previous_cols) == VT_DefaultDim){
        if(cols != ValueSystem::AUTODIM && !vs.isEqual(vs.dimDefaultValue(previous_cols), cols)){
            // A default value needs to be adjusted
            for(size_t i = 0; i < ncols; i++){
                ValueIndex block_cols = col_frame[i];
                if(vs.getType(block_cols) != VT_DefaultDim) continue;
                if(flex_col != NONE){
                    error(ast.getSelection(pn), "Automatic dimensions are ambiguous");
                    return;
                }
                flex_col = i;
            }
        }else{
            // Take defaults
            for(size_t i = 0; i < ncols; i++){
                ValueIndex block_cols = col_frame[i];
                if(vs.getType(block_cols) != VT_DefaultDim) continue;
                col_frame[i] = vs.dimDefaultValue(block_cols);
            }
            cols = vs.dimDefaultValue(previous_cols);
            ts.setMatCols(propogated_type, cols);
        }
    }

    if(flex_col != NONE){
        if(cols == ValueSystem::AUTODIM){
            if(col_frame[flex_col] == ValueSystem::AUTODIM){
                // No previous result - failure
                error(ast.getSelection(pn), "Failed to infer dimensions");
                return;
            }else{
                // Previous default is taken
                cols = vs.dimDefaultValue(previous_cols);
            }
        }

        ValueIndex flex_col_dims = cols;
        for(size_t i = 0; i < flex_col; i++) flex_col_dims = vs.subDim(flex_col_dims, col_frame[i]);
        for(size_t i = flex_col + 1; i < ncols; i++) flex_col_dims = vs.subDim(flex_col_dims, col_frame[i]);
        col_frame[flex_col] = flex_col_dims;

        ts.setMatCols(propogated_type, cols);
    }

    // Visit child nodes
    bool all_values = true;
    for(size_t i = 0; i < nrows; i++){
        for(size_t j = 0; j < ncols; j++){
            ParseNode arg = ast.arg(pn, j + i*ncols);
            refine(arg, row_frame[i], col_frame[j]);
            ValueIndex found_rows = blockRows(arg);
            ValueIndex found_cols = blockCols(arg);

            const bool row_bad = (found_rows != ValueSystem::UNKNOWN && row_frame[i] != ValueSystem::UNKNOWN &&
                                  !vs.isEqual(found_rows, row_frame[i]));
            const bool col_bad = (found_cols != ValueSystem::UNKNOWN && col_frame[j] != ValueSystem::UNKNOWN &&
                                  !vs.isEqual(found_cols, col_frame[j]));
            if(row_bad || col_bad){
                std::string err = "Dimension error: expected ";
                vs.writeValue(row_frame[i], err);
                err += "×";
                vs.writeValue(col_frame[j], err);
                err += ", but found ";
                vs.writeValue(found_rows, err);
                err += "×";
                vs.writeValue(found_cols, err);
                error(ast.getSelection(arg), err);
                return;
            }
            if(getValue(arg) == ValueSystem::UNKNOWN) all_values = false;
        }
    }

    if(all_values){
        const size_t val_start = expr_val_scratch.size();
        for(size_t i = 0; i < nargs; i++)
            expr_val_scratch.push_back(getValue(ast.arg(pn, i)));
        const ValueIndex folded = vs.createBlockMatrix(
            nrows, ncols,
            std::span<const ValueIndex>(expr_val_scratch.data() + val_start, nargs));
        expr_val_scratch.resize(val_start);
        if(folded != ValueSystem::UNKNOWN) makeValue(pn, folded);
    }
}

ValueIndex Compiler::getValue(ParseNode pn) const noexcept {
    if(pn == nullptr) return ValueSystem::UNKNOWN;
    ParseNode simplified = ast.getSimplification(pn);
    if(simplified == nullptr) return ValueSystem::UNKNOWN;
    assert(simplified != nullptr);
    if(ast.getOp(simplified) != Code::OP_VALUE) return ValueSystem::UNKNOWN;
    else return ast.getValueIndex(simplified);
}

void Compiler::makeValue(ParseNode pn, ValueIndex val) {
    Typeset::Selection sel = ast.getSelection(pn);
    ParseNode val_node = ast.addTerminal(Code::OP_VALUE, sel);
    ast.setValueIndex(val_node, val);
    ast.setInferredType(val_node, ast.getInferredType(pn));
    ast.setSimplification(pn, val_node);
}

ValueIndex Compiler::blockRows(ParseNode pn) const noexcept {
    return ts.blockRows(ast.getInferredType(pn));
}

ValueIndex Compiler::blockCols(ParseNode pn) const noexcept {
    return ts.blockCols(ast.getInferredType(pn));
}

ValueIndex Compiler::blockRowsWithScalarExpansions(ParseNode pn) const noexcept {
    const Typeset::Selection& sel = ast.getSelection(pn);
    if(sel.isTextSelection()
       && (sel.right.index - sel.left.index == 1)
       && (sel.left.charRight() == '0' || sel.left.charRight() == '1')) return ValueSystem::DEFAULT_SCALAR_DIM;

    return ts.blockRows(ast.getInferredType(pn));
}

ValueIndex Compiler::blockColsWithScalarExpansions(ParseNode pn) const noexcept {
    const Typeset::Selection& sel = ast.getSelection(pn);
    if(sel.isTextSelection()
        && (sel.right.index - sel.left.index == 1)
        && (sel.left.charRight() == '0' || sel.left.charRight() == '1')) return ValueSystem::DEFAULT_SCALAR_DIM;

    return ts.blockCols(ast.getInferredType(pn));
}

static bool hasValueReturn(const Code::ParseTree& ast, ParseNode pn) noexcept {
    if(pn == nullptr) return false;
    const Code::Op op = ast.getOp(pn);
    if(op == Code::OP_RETURN) return true;
    if(op == Code::OP_ALGORITHM || op == Code::OP_LAMBDA) return false;
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        if(hasValueReturn(ast, ast.arg(pn, i))) return true;
    }
    return false;
}

ParseNode Compiler::invoke(
        const FuncInvocation& invocation, bool is_declaration,
        bool allow_pending_recursion, bool* was_pending) {
    if(was_pending) *was_pending = false;
    TypeIndex fn_index = invocation.fn;
    ParseNode fn = ts.getFuncNode(fn_index);
    ParseNode val_caps = ast.valCapList(fn);
    ParseNode ref_caps = ast.refCapList(fn);
    const size_t nparams = ast.getNumArgs(ast.paramList(fn));
    const size_t nval = ts.getNumValCap(fn_index);
    const size_t nref = ts.getNumRefCap(fn_index);

    // Instantiate the generic function
    const auto& result = invoked_functions.insert({invocation, nullptr});
    auto it = result.first;
    const bool was_inserted = result.second;

    ParseNode invoked_fn;
    if(was_inserted || is_declaration){
        ParseNode ret_node = (ast.getOp(fn) == Code::OP_ALGORITHM) ? ast.algRetType(fn) : nullptr;
        const TypeIndex return_constraint = (ret_node == nullptr) ? TypeSystem::UNINITIALISED : ast.getInferredType(ret_node);

        if(is_declaration){
            invoked_fn = fn;
        }else{
            invoked_fn = ast.cloneSubtree(fn);
            fn_index = ts.createFunction(invoked_fn, nval, nref);
            ts.setReturnType(fn_index, return_constraint);
            ast.setInferredType(invoked_fn, fn_index);
        }
        it->second = invoked_fn;

        if(ast.getOp(fn) == Code::OP_ALGORITHM &&
           return_constraint == TypeSystem::UNINITIALISED &&
           !hasValueReturn(ast, ast.body(fn))){
            ts.setReturnType(fn_index, TypeSystem::VOID);
        }

        rsc().symbol_table.backupTypes(fn);

        // Set value captures
        for(size_t i = 0; i < nval; i++){
            TypeIndex valtype = fn_invocation_arg_types[invocation.arg_start + nparams + i];
            ts.setValCapType(fn_index, i, valtype);

            ParseNode valcap = ast.arg(val_caps, i);
            if(ast.getOp(valcap) != Code::OP_IDENTIFIER) continue;
            if(Symbol* sym = ast.getSym(valcap)) sym->type = valtype;
        }

        // Set reference captures
        const size_t ref_cap_frame = ast.getRefCapFrame(ref_caps);
        for(size_t i = 0; i < nref; i++){
            TypeIndex reftype = fn_invocation_arg_types[invocation.arg_start+nparams+nval+i];
            ts.setRefCapType(fn_index, i, reftype);
            rsc().symbol_table.symbols[rsc().symbol_table.refCapSymIndex(ref_cap_frame, i)]->type = reftype;
        }

        ParseNode invoked_params = ast.paramList(invoked_fn);

        for(size_t i = 0; i < nparams; i++){
            ParseNode param = ast.arg(invoked_params, i);
            if(ast.getOp(param) == Code::OP_EQUAL) param = ast.lhs(param);
            if(ast.getOp(param) == Code::OP_IN) param = ast.lhs(param);
            const TypeIndex param_type = fn_invocation_arg_types[invocation.arg_start + i];
            ast.setInferredType(param, param_type);

            if(ast.getOp(param) != Code::OP_IDENTIFIER) continue;
            if(Symbol* sym = ast.getSym(param)) sym->type = param_type;
        }

        const bool was_specialising_fn = is_specialising_fn;
        is_specialising_fn |= !is_declaration;
        const TypeIndex prev_fn_type = current_fn_type;
        current_fn_type = (return_constraint == TypeSystem::UNINITIALISED) ? fn_index : TypeSystem::INVALID;
        std::vector<DeferredNestedDecl> nested_decls;
        auto* prev_deferred = active_deferred_decls;
        active_deferred_decls = &nested_decls;
        ++control_flow_depth;
        TypeIndex inferred_type = typeAlgBody(invoked_fn, return_constraint);
        --control_flow_depth;
        active_deferred_decls = prev_deferred;
        current_fn_type = prev_fn_type;
        is_specialising_fn = was_specialising_fn;

        if(return_constraint == TypeSystem::UNINITIALISED){
            ts.setReturnType(fn_index, inferred_type);
        }else if(!ts.isSubtype(inferred_type, return_constraint)){
            error(ast.getSelection(fn), "Inferred return type does not match specificier");
        }

        if(is_declaration){
            for(const DeferredNestedDecl& decl : nested_decls){
                if(ts.getReturnType(decl.fn_type) != TypeSystem::UNINITIALISED) continue;
                FuncInvocation nested_inv;
                nested_inv.typer = this;
                nested_inv.fn = decl.fn_type;
                nested_inv.arg_start = fn_invocation_arg_types.size();
                fn_invocation_arg_types.insert(
                    fn_invocation_arg_types.end(), decl.arg_types.begin(), decl.arg_types.end());
                invoke(nested_inv, true);
            }
        }

        // Preserve function-set widenings on ref-captured outer/global variables across restoreTypes
        std::vector<std::pair<Symbol*, TypeIndex>> widened_ref_fns;
        for(size_t i = 0; i < nref; i++){
            Symbol* ref_sym = rsc().symbol_table.symbols[rsc().symbol_table.refCapSymIndex(ref_cap_frame, i)];
            if(ts.getTypeKindIndex(ref_sym->type) == TKI_FunctionSet)
                widened_ref_fns.push_back({ref_sym, ref_sym->type});
        }

        rsc().symbol_table.restoreTypes(DEBUG_ONLY(fn));

        for(const auto& [ref_sym, widened_type] : widened_ref_fns){
            const TypeKindIndex restored_kind = ts.getTypeKindIndex(ref_sym->type);
            if(restored_kind == TKI_Function || restored_kind == TKI_FunctionSet)
                ref_sym->type = ts.commonParent(ref_sym->type, widened_type);
        }
    }else{
        fn_invocation_arg_types.resize(invocation.arg_start);
        invoked_fn = it->second;
        fn_index = ast.getInferredType(invoked_fn);

        if(ts.getReturnType(fn_index) == TypeSystem::UNINITIALISED){
            if(allow_pending_recursion){
                if(was_pending) *was_pending = true;
            }else{
                error(ast.getSelection(fn), "Recursive function requires return type specifier");
                ts.setReturnType(fn_index, TypeSystem::UNKNOWN);
            }
        }
    }

    return invoked_fn;
}

TypeIndex Compiler::typeAlgBody(ParseNode fn, TypeIndex ret_constraint) {
    // EVENTUALLY: rules for IDE interaction updates don't apply in generic instantiations
    //       (object member resolution and keyword resolution)
    TypeIndex ret_type_backup = ret_type;
    ret_type = (ret_constraint == TypeSystem::UNINITIALISED) ? TypeSystem::INVALID : ret_constraint;
    ParseNode body = ast.body(fn);
    if(ast.getOp(fn) == Code::OP_LAMBDA){
        typeExprTop(body);
        ret_type = ast.getInferredType(body);
    }else{
        typeStmt(body);  // Note: this invalidates the iterator!!!
        if(ret_type == TypeSystem::INVALID) ret_type = TypeSystem::VOID;  // No return => void
    }

    // Detect unconditional direct or mutual infinite recursion (no branching before call)
    auto findUnconditionalCycle = [&](ParseNode root_fn) -> bool {
        std::vector<ParseNode> visited;
        auto collectCalls = [&](auto&& self, ParseNode node, std::vector<ParseNode>& out) -> void {
            if(node == nullptr) return;
            const Code::Op op = ast.getOp(node);
            if(op == Code::OP_IF || op == Code::OP_IF_ELSE || op == Code::OP_SWITCH ||
               op == Code::OP_CASES || op == Code::OP_WHILE || op == Code::OP_FOR ||
               op == Code::OP_RANGED_FOR || op == Code::OP_ALGORITHM || op == Code::OP_LAMBDA)
                return;
            if(op == Code::OP_CALL){
                ParseNode callee = ast.arg<0>(node);
                if(callee != nullptr && ast.getOp(callee) == Code::OP_IDENTIFIER){
                    const TypeIndex ct = ast.getInferredType(callee);
                    if(ts.getTypeKindIndex(ct) == TKI_Function){
                        if(ParseNode target = ts.getFuncNode(ct))
                            out.push_back(target);
                    }
                }
            }
            const size_t n = ast.getNumArgs(node);
            for(size_t i = 0; i < n; i++){
                ParseNode child = ast.arg(node, i);
                if(child == nullptr) continue;
                const Code::Op cop = ast.getOp(child);
                if(cop == Code::OP_IF || cop == Code::OP_IF_ELSE || cop == Code::OP_SWITCH ||
                   cop == Code::OP_WHILE || cop == Code::OP_FOR || cop == Code::OP_RANGED_FOR)
                    break;
                self(self, child, out);
                if(cop == Code::OP_RETURN || cop == Code::OP_RETURN_EMPTY)
                    break;
            }
        };
        auto dfs = [&](auto&& self, ParseNode cur) -> bool {
            std::vector<ParseNode> targets;
            collectCalls(collectCalls, ast.body(cur), targets);
            for(ParseNode next : targets){
                if(next == root_fn) return true;
                if(std::find(visited.begin(), visited.end(), next) != visited.end()) continue;
                visited.push_back(next);
                if(self(self, next)) return true;
            }
            return false;
        };
        return dfs(dfs, root_fn);
    };
    if(findUnconditionalCycle(fn))
        error(ast.getSelection(fn), "Unconditional infinite recursion detected");

    // Definite-return check for block-bodied non-void functions
    if(body != nullptr && ast.getOp(body) == Code::OP_BLOCK &&
       ret_type != TypeSystem::VOID && ret_type != TypeSystem::INVALID &&
       ret_type != TypeSystem::UNKNOWN && ret_type != TypeSystem::ERROR){
        auto alwaysReturns = [&](auto&& self, ParseNode node) -> bool {
            if(node == nullptr) return false;
            auto blockReturns = [&](ParseNode blk) -> bool {
                const size_t n = ast.getNumArgs(blk);
                for(size_t i = 0; i < n; i++){
                    if(self(self, ast.arg(blk, i))) return true;
                }
                return false;
            };
            switch(ast.getOp(node)){
                case Code::OP_ASSERT: {
                    const ValueIndex v = getValue(ast.child(node));
                    return v != ValueSystem::UNKNOWN && vs.isFalse(v);
                }
                case Code::OP_BLOCK: return blockReturns(node);
                case Code::OP_IF_ELSE: return self(self, ast.arg<1>(node)) && self(self, ast.arg<2>(node));
                case Code::OP_LEXICAL_SCOPE: return blockReturns(node);
                case Code::OP_RETURN: return true;
                case Code::OP_RETURN_EMPTY: return true;
                case Code::OP_SWITCH: {
                    const size_t n = ast.getNumArgs(node);
                    bool has_default = false;
                    for(size_t i = 1; i < n; i++){
                        ParseNode clause = ast.arg(node, i);
                        if(clause == nullptr) continue;
                        if(ast.getOp(clause) == Code::OP_DEFAULT) has_default = true;
                        ParseNode cbody = ast.rhs(clause);
                        if(cbody != nullptr && !self(self, cbody)) return false;
                    }
                    return has_default;
                }
                default: return false;
            }
        };
        if(!alwaysReturns(alwaysReturns, body))
            error(ast.getSelection(fn), "Not all control paths return a value");
    }

    TypeIndex resolved_type = ret_type;
    ret_type = ret_type_backup;

    return resolved_type;
}

size_t Compiler::getNumInputTypes(TypeIndex fn) const noexcept {
    ParseNode pn = ts.getFuncNode(fn);
    return ast.getNumArgs(ast.paramList(pn)) + ts.getNumRefCap(fn) + ts.getNumValCap(fn);
}

bool Compiler::invocationEquality(const FuncInvocation& a, const FuncInvocation& b) const noexcept {
    assert(a.typer != nullptr && a.typer == this && b.typer != nullptr && b.typer == this);

    // EVENTUALLY: would you be better off memoising types to directly compare indices here,
    //             e.g. like KiCAS?

    if(ast.getScopeSegment(ts.getFuncNode(a.fn)) != ast.getScopeSegment(ts.getFuncNode(b.fn))) return false;
    const size_t num_input_types = getNumInputTypes(a.fn);
    for(size_t i = 0; i < num_input_types; i++)
        if(!ts.isEqual(fn_invocation_arg_types[a.arg_start + i], fn_invocation_arg_types[b.arg_start + i]))
            return false;

    return true;
}

size_t Compiler::invocationHash(const FuncInvocation& invocation) const noexcept {
    assert(invocation.typer != nullptr && invocation.typer == this);
    TypeIndex fn = invocation.fn;
    ParseNode fn_pn = ts.getFuncNode(fn);
    const size_t sze = getNumInputTypes(fn);

    size_t hash = std::hash<size_t>{}(ast.getScopeSegment(fn_pn));
    for(size_t i = 0; i < sze; i++)
        hash ^= (hash << 5) ^ (hash >> 2) ^ ts.hash(fn_invocation_arg_types[invocation.arg_start + i]);

    return hash;
}

bool Compiler::InvocationEquality::operator()(const FuncInvocation& a, const FuncInvocation& b) const noexcept {
    return a.typer->invocationEquality(a, b);
}

size_t Compiler::InvocationHash::operator()(const FuncInvocation& invocation) const noexcept {
    return invocation.typer->invocationHash(invocation);
}

}  // namespace Forscape
