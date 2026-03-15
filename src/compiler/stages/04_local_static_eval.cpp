#include "04_local_static_eval.h"

#include <expr_add.h>
#include <expr_call.h>
#include <expr_class.h>
#include <expr_lambda.h>
#include <expr_literal.h>
#include <expr_read_field.h>
#include <expr_read_var.h>
#include <expr_this_member.h>
#include <expr_this_member_from_field.h>
#include <stmt_assign.h>
#include <stmt_block.h>
#include <stmt_import.h>
#include <stmt_no_op.h>
#include <stmt_print.h>
#include <stmt_return.h>
#include <value_algorithm.h>
#include <value_big_int.h>
#include <value_big_rat.h>
#include <value_cas_expr.h>
#include <value_float.h>
#include <value_native_pos_rat.h>

#include "forscape_settings_diff.h"

namespace Forscape {

class AstBuilder {
public:
    AstBuilder(ModuleSharedResources& rsc) noexcept;
    void buildAstFromParseTree();

private:
    ModuleSharedResources& rsc;
    size_t class_member_symbol_start = 0;

    Ast::Stmt* convertParseNodeToStmt(ParseNodePtr pn);
    Ast::Expr* convertParseNodeToExpr(ParseNodePtr pn);
    std::vector<Ast::Stmt*> parseChildStatements(ParseNodePtr pn);
    std::vector<Ast::Expr*> parseChildExpressions(ParseNodePtr pn);

    Ast::Stmt* buildAlgorithm(ParseNodePtr pn);
    Ast::Stmt* buildAssign(ParseNodePtr pn);
    Ast::Stmt* buildClass(ParseNodePtr pn);
    Ast::Stmt* buildLexicalScope(ParseNodePtr pn);
    Ast::Stmt* buildModuleInitialisation(ParseNodePtr pn);

    Ast::Lambda* convertAlgorithmOrLambdaToExpr(ParseNodePtr pn);
    Ast::ClassExpr* convertParseNodeToClass(ParseNodePtr pn);
    Ast::Expr* buildAddition(ParseNodePtr pn);
    Ast::Expr* buildCall(ParseNodePtr pn);
    Ast::Expr* buildDecimalLiteral(ParseNodePtr pn);
    Ast::Expr* buildIdentifier(ParseNodePtr pn);
    Ast::Expr* buildIntegerLiteral(ParseNodePtr pn);
    Ast::Expr* buildPotentialClassMember(ParseNodePtr pn);
    Ast::Expr* buildScientificLiteral(ParseNodePtr pn);
    Ast::Expr* buildScopeAccess(ParseNodePtr pn);
    Ast::Expr* buildSymbolicDeclaration(ParseNodePtr pn);

    void makeError(ParseNodePtr pn, Code::ErrorCode code);
};

AstBuilder::AstBuilder(ModuleSharedResources& rsc) noexcept
    : rsc(rsc) {}

// Why do we need to make another AST on top of the CAS?
// The AST needs to point back to ParseNodes, and potentially to parent nodes. This is not conducive to memoisation.
// Therefore the CAS AST cannot represent the program.

// Why can't we re-use the ParseTree for the other non-memoised tree?
// An AST node has a type, whereas a ParseNode is generic... but that isn't convincing, because the AST is refinement typed.
// Encapsulation at the cost of more interfaces between systems

void AstBuilder::makeError(ParseNodePtr pn, Code::ErrorCode code) {
    const Typeset::Selection& sel = Code::ParseTree::getSelection(pn);
    Error error(sel, code);
    rsc.error_list.addError(error);

    if(rsc.first_error == nullptr) rsc.first_error = &rsc.error_list.getHead()->getError();
}

std::vector<Ast::Stmt*> AstBuilder::parseChildStatements(ParseNodePtr pn) {
    std::vector<Ast::Stmt*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToStmt(child_pn);
    }

    return children;
}

std::vector<Ast::Expr*> AstBuilder::parseChildExpressions(ParseNodePtr pn) {
    std::vector<Ast::Expr*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToExpr(child_pn);
    }

    return children;
}

Ast::Lambda* AstBuilder::convertAlgorithmOrLambdaToExpr(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_ALGORITHM
           || Code::ParseTree::getOp(pn) == Code::OP_LAMBDA);

    ParseNodePtr val_cap_list_pn = Code::ParseTree::arg(pn, 0);
    ParseNodePtr ref_cap_list_pn = Code::ParseTree::arg(pn, 1);
    ParseNodePtr param_list_pn = Code::ParseTree::arg(pn, 2);
    ParseNodePtr body_pn = Code::ParseTree::arg(pn, 3);

    // Get Symbols captured by value
    std::vector<const Symbol*> val_caps;
    if(val_cap_list_pn){
        const size_t val_cap_nargs = Code::ParseTree::numArgs(val_cap_list_pn);
        val_caps.resize(val_cap_nargs);
        for(size_t i = val_cap_nargs; i-->0;){
            ParseNodePtr child = Code::ParseTree::arg(val_cap_list_pn, i);
            const size_t val_cap_var_id = Code::ParseTree::getFlag(child);
            val_caps[i] = &rsc.symbol_table.symbols[val_cap_var_id];
        }
    }

    // Get Symbols captured by reference
    std::vector<const Symbol*> ref_caps;
    std::vector<const Symbol*> ref_creations;
    const size_t ref_cap_nargs = Code::ParseTree::numArgs(ref_cap_list_pn);
    for(size_t i = ref_cap_nargs; i-->0;){
        ParseNodePtr child = Code::ParseTree::arg(ref_cap_list_pn, i);
        const size_t ref_cap_var_id = Code::ParseTree::getFlag(child);
        const bool is_declared = Code::ParseTree::getOp(child) != Code::OP_READ_UPVALUE;
        const Symbol* sym = &rsc.symbol_table.symbols[ref_cap_var_id];
        if(is_declared) ref_creations.push_back(sym);
        else ref_caps.push_back(sym);
    }

    rsc.settings.enterScope();

    // Get parameters
    const size_t parameter_source_offset = Code::ParseTree::getFlag(param_list_pn);
    std::vector<Ast::Expr*> type_constraints;
    std::vector<Ast::Expr*> default_args;
    const size_t param_nargs = Code::ParseTree::numArgs(param_list_pn);
    type_constraints.resize(param_nargs);
    bool begun_default_args = false;
    for(size_t i = 0; i < param_nargs; i++){
        ParseNodePtr child = Code::ParseTree::arg(param_list_pn, i);

        // Parse any default argument
        if(Code::ParseTree::getOp(child) == Code::OP_EQUAL){
            if(!begun_default_args){
                begun_default_args = true;
                default_args.reserve(param_nargs - i);
            }
            ParseNodePtr default_arg_pn = Code::ParseTree::arg(child, 1);
            Ast::Expr* default_arg_expr = convertParseNodeToExpr(default_arg_pn);
            default_args.push_back(default_arg_expr);

            child = Code::ParseTree::arg(child, 0);
        }else{
            assert(!begun_default_args);  // DO THIS: user error message
        }

        // Parse any type constraint
        if(Code::ParseTree::getOp(child) == Code::OP_IN){
            ParseNodePtr type_pn = Code::ParseTree::arg(child, 1);
            Ast::Expr* type_expr = convertParseNodeToExpr(type_pn);
            type_constraints[i] = type_expr;
        }else{
            type_constraints[i] = nullptr;
            // DO THIS: how to add Any type?
            //    I think types constraints need to be expressions?
            //    How do Types relate to Expressions and Values?
        }
    }

    Ast::Stmt* body = convertParseNodeToStmt(body_pn);

    rsc.settings.leaveScope();

    std::vector<const Symbol*> scope_vars;
    rsc.symbol_table.getScopeSymbols(pn, scope_vars);

    return new Ast::Lambda(
        rsc.module_id,
        scope_vars,
        val_caps,
        ref_creations,
        ref_caps,
        parameter_source_offset,
        type_constraints,
        default_args,
        body,
        pn);
}

Ast::ClassExpr* AstBuilder::convertParseNodeToClass(ParseNodePtr pn) {
    // The class has two responsibilities:
    // 1) Bind keywords to members
    // 2) Provide an implicit "this" in each method

    // Get member variables
    const size_t scope_index = Code::ParseTree::getFlag(pn);
    const auto& scopes = rsc.symbol_table.scope_segments;
    const size_t members_begin = scopes[scope_index].first_sym_index;

    FORSCAPE_UNORDERED_MAP<std::string_view, Ast::MemberInfo> class_member_map;

    // Add expressions to lookup parents later
    ParseNodePtr parents = Code::ParseTree::arg(pn, 0);
    std::vector<Ast::Expr*> parent_exprs;
    std::vector<Typeset::Selection> parent_selections;
    if(parents){
        parent_exprs = parseChildExpressions(parents);
        for(size_t i = 0; i < Code::ParseTree::numArgs(parents); i++){
            ParseNodePtr parent = Code::ParseTree::arg(parents, i);
            parent_selections.push_back(Code::ParseTree::getSelection(parent));
        }
    }

    // Get member initialisers
    const size_t old_class_member_symbol_start = class_member_symbol_start;
    class_member_symbol_start = members_begin;
    ParseNodePtr members = Code::ParseTree::arg(pn, 1);
    const size_t num_member_nodes = Code::ParseTree::numArgs(members);
    for(size_t i = 0; i < num_member_nodes; i++){
        ParseNodePtr member = Code::ParseTree::arg(members, i);
        const Code::Op op = Code::ParseTree::getOp(member);
        switch(op){
            case Code::OP_PUBLIC: break;
            case Code::OP_PRIVATE: break;

            case Code::OP_ALGORITHM: {
                ParseNodePtr name = Code::ParseTree::arg(member, 4);
                if(Code::ParseTree::getOp(name) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc.symbol_table.symbols[Code::ParseTree::getFlag(name)];
                const size_t local_index = rsc.symbol_table.getIndex(&symbol) - members_begin;
                Ast::Expr* initialiser = convertAlgorithmOrLambdaToExpr(member);
                const Ast::MemberInfo info(local_index, symbol, initialiser);
                class_member_map.insert({rsc.getSource(symbol), info});
            }
            break;

            case Code::OP_CLASS: {
                ParseNodePtr name = Code::ParseTree::arg(member, 2);
                if(Code::ParseTree::getOp(name) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc.symbol_table.symbols[Code::ParseTree::getFlag(name)];
                const size_t local_index = rsc.symbol_table.getIndex(&symbol) - members_begin;
                Ast::Expr* initialiser = convertParseNodeToClass(member);
                const Ast::MemberInfo info(local_index, symbol, initialiser);
                class_member_map.insert({rsc.getSource(symbol), info});
            }
            break;

            case Code::OP_ASSIGN:
            case Code::OP_EQUAL:{
                Ast::Expr* type_constraint = nullptr;
                ParseNodePtr lhs = Code::ParseTree::arg(member, 0);
                if(Code::ParseTree::getOp(lhs) == Code::OP_IN){
                    ParseNodePtr type_node = Code::ParseTree::arg(lhs, 1);
                    type_constraint = convertParseNodeToExpr(type_node);
                    lhs = Code::ParseTree::arg(lhs, 0);
                }

                if(Code::ParseTree::getOp(lhs) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc.symbol_table.symbols[Code::ParseTree::getFlag(lhs)];
                const size_t local_index = rsc.symbol_table.getIndex(&symbol) - members_begin;
                ParseNodePtr init_node = Code::ParseTree::arg(member, 1);
                Ast::Expr* initialiser = convertParseNodeToExpr(init_node);
                const Ast::MemberInfo info(local_index, symbol, initialiser, type_constraint);
                class_member_map.insert({rsc.getSource(symbol), info});
            }
            break;

            case Code::OP_IN:{
                ParseNodePtr type_node = Code::ParseTree::arg(member, 1);
                Ast::Expr* type_constraint = convertParseNodeToExpr(type_node);
                ParseNodePtr lhs = Code::ParseTree::arg(member, 0);

                if(Code::ParseTree::getOp(lhs) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc.symbol_table.symbols[Code::ParseTree::getFlag(lhs)];
                const size_t local_index = rsc.symbol_table.getIndex(&symbol) - members_begin;
                const Ast::MemberInfo info(local_index, symbol, nullptr, type_constraint);
                class_member_map.insert({rsc.getSource(symbol), info});
            }
            break;

            case Code::OP_IDENTIFIER: {
                if(Code::ParseTree::getOp(pn) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc.symbol_table.symbols[Code::ParseTree::getFlag(pn)];
                const size_t local_index = rsc.symbol_table.getIndex(&symbol) - members_begin;
                const Ast::MemberInfo info(local_index, symbol);
                class_member_map.insert({rsc.getSource(symbol), info});
            }
            break;

            default:
                assert(rsc.first_error != nullptr);
                break;
        }
    }
    class_member_symbol_start = old_class_member_symbol_start;

    Ast::ClassExpr* class_expr = new Ast::ClassExpr(parent_exprs, parent_selections, class_member_map);

    return class_expr;
}

Ast::Stmt* AstBuilder::buildAlgorithm(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_ALGORITHM);

    ParseNodePtr id = Code::ParseTree::arg(pn, 4);
    Ast::Expr* id_node = convertParseNodeToExpr(id);

    return new Ast::Assign(id, id_node, convertAlgorithmOrLambdaToExpr(pn));
}

Ast::Stmt* AstBuilder::buildAssign(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_ASSIGN);

    ParseNodePtr id = Code::ParseTree::arg(pn, 0);
    Ast::Expr* id_node = convertParseNodeToExpr(id);

    return new Ast::Assign(id, id_node, convertParseNodeToExpr(Code::ParseTree::arg(pn, 1)));
}

Ast::Stmt* AstBuilder::buildClass(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_CLASS);

    ParseNodePtr name_ptr = Code::ParseTree::arg(pn, 2);
    Ast::Expr* name = convertParseNodeToExpr(name_ptr);

    return new Ast::Assign(name_ptr, name, convertParseNodeToClass(pn));
}

Ast::Stmt* AstBuilder::buildLexicalScope(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_LEXICAL_SCOPE);

    rsc.settings.enterScope();
    // TODO: if settings decisions are made downstream, need to retain scope or otherwise indicate point to revert settings
    Ast::Stmt* stmt = new Ast::Block(parseChildStatements(pn));
    rsc.settings.leaveScope();
    return stmt;
}

Ast::Stmt* AstBuilder::buildModuleInitialisation(ParseNodePtr pn) {
    // Variables from the import-type statement are already linked, but initialise the module

    ParseNodePtr file_ref = Code::ParseTree::arg(pn, 0);
    assert(Code::ParseTree::getOp(file_ref) == Code::OP_FILE_REF);
    const size_t module_id = Code::ParseTree::getFlag(file_ref);
    return new Ast::Import(module_id, pn);
}

Ast::Stmt* AstBuilder::convertParseNodeToStmt(ParseNodePtr pn) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_ALGORITHM: return buildAlgorithm(pn);
        case Code::OP_ASSIGN: return buildAssign(pn);
        case Code::OP_BLOCK: return new Ast::Block(parseChildStatements(pn));
        case Code::OP_CLASS: return buildClass(pn);
        case Code::OP_EXPR_STMT: return new Ast::Return(convertParseNodeToExpr(Code::ParseTree::arg(pn, 0)));
                                            // DO THIS: using "Ast::Return" here is terrible
        case Code::OP_FROM_IMPORT: return buildModuleInitialisation(pn);
        case Code::OP_IMPORT: return buildModuleInitialisation(pn);
        case Code::OP_LEXICAL_SCOPE: return buildLexicalScope(pn);
        case Code::OP_PRINT: return new Ast::Print(parseChildExpressions(pn));
        case Code::OP_RETURN: return new Ast::Return(convertParseNodeToExpr(Code::ParseTree::arg(pn, 0)));
        case Code::OP_SETTINGS_UPDATE: rsc.settings.applyDiff(rsc.getSettingsDiff(pn)); return new Ast::NoOp();

        default:
            makeError(pn, Code::ErrorCode::UNRECOGNIZED_STMT);
            return new Ast::NoOp();
    }
}

Ast::Expr* AstBuilder::buildAddition(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_ADDITION);

    return new Ast::Add(parseChildExpressions(pn));
}

Ast::Expr* AstBuilder::buildCall(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_CALL);

    Ast::Expr* l_value = convertParseNodeToExpr(Code::ParseTree::arg(pn, 0));

    const size_t num_positional_args = Code::ParseTree::getFlag(pn);
    std::vector<Ast::Expr*> positional_args;
    positional_args.resize(num_positional_args);
    for(size_t i = num_positional_args; i-->0;)
        positional_args[i] = convertParseNodeToExpr(Code::ParseTree::arg(pn, i+1));

    const size_t num_named_args = Code::ParseTree::numArgs(pn) - num_positional_args - 1;
    std::vector<std::pair<std::string_view, Ast::Expr*>> named_args;
    named_args.resize(num_named_args);
    for(size_t i = num_named_args; i-->0;){
        ParseNodePtr named_arg_pn = Code::ParseTree::arg(pn, i + 1 + num_positional_args);
        ParseNodePtr name_pn = Code::ParseTree::arg(named_arg_pn, 0);
        const std::string_view name = rsc.getSource(name_pn);
        Ast::Expr* arg_value = convertParseNodeToExpr(Code::ParseTree::arg(named_arg_pn, 1));
        named_args[i] = std::make_pair(name, arg_value);
    }

    return new Ast::Call(l_value, positional_args, named_args, pn);
}

Ast::Expr* AstBuilder::buildDecimalLiteral(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_DECIMAL_LITERAL);

    const std::string_view src = rsc.getSource(pn);

    Ast::Value* val;

    switch(rsc.settings.getRationalConversionOption()){
        case RationalConversionOption::CONVERT_TO_FLOAT: val = new Ast::Float(src); break;
        case RationalConversionOption::ARBITRARY_PRECISION: val = Ast::BigRat::fromDecimal(src); break;
        case RationalConversionOption::CONVERT_ON_OVERFLOW: val = Ast::NativePosRat::fromDecimal(src); break;
        default: assert(false); return nullptr;
    }

    return new Ast::Literal(val);
}

Ast::Expr* AstBuilder::buildScientificLiteral(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_SCIENTIFIC_LITERAL);

    const std::string_view src = rsc.getSource(pn);

    Ast::Value* val;

    switch(rsc.settings.getRationalConversionOption()){
    case RationalConversionOption::CONVERT_TO_FLOAT: val = new Ast::Float(src); break;
    case RationalConversionOption::ARBITRARY_PRECISION: val = Ast::BigRat::fromScientific(src); break;
    case RationalConversionOption::CONVERT_ON_OVERFLOW: val = Ast::NativePosRat::fromScientific(src); break;
    default: assert(false); return nullptr;
    }

    return new Ast::Literal(val);
}

Ast::Expr* AstBuilder::buildIntegerLiteral(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_INTEGER_LITERAL);

    const std::string_view src = rsc.getSource(pn);

    // TODO: should this always be a big-union like Python? Or something optional?
    Ast::Value* val = Ast::BigInt::fromString(src);

    return new Ast::Literal(val);
}

Ast::Expr* AstBuilder::buildIdentifier(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_IDENTIFIER);

    const SymbolIndex index = Code::ParseTree::getFlag(pn);
    assert(index != NONE);
    const Symbol& sym = rsc.symbol_table.symbols[index];
    if(sym.declaration_closure_depth == CLASS_CLOSURE_DEPTH)
        return new Ast::ReadThisMember(rsc.getSource(sym));

    Ast::Expr* expr = new Ast::ReadVar(&sym);
    if(index < class_member_symbol_start)
        expr = new Ast::ReadThisMemberFromField(rsc.getSource(sym), sym.sel(), expr);
    return expr;
}

Ast::Expr* AstBuilder::buildPotentialClassMember(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_MAYBE_MEMBER);

    const size_t sym_id = Code::ParseTree::getFlag(pn);
    return new Ast::ReadThisMemberFromField(
        rsc.getSource(rsc.symbols()[sym_id]), Code::ParseTree::getSelection(pn));
}

Ast::Expr* AstBuilder::buildScopeAccess(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_SCOPE_ACCESS);

    Ast::Expr* lhs = convertParseNodeToExpr(Code::ParseTree::arg(pn, 0));
    // const std::string_view keyword = rsc->getSource(Code::ParseTree::arg(pn, 1));
    // DO THIS: this violates lifetimes by directly accessing the source text.
    const std::string_view keyword = Code::ParseTree::getSelection(Code::ParseTree::arg(pn, 1)).strView();
    const Typeset::Selection& sel = Code::ParseTree::getSelection(pn);

    return new Ast::ReadField(lhs, pn, keyword, sel);
}

Ast::Expr* AstBuilder::buildSymbolicDeclaration(ParseNodePtr pn) {
    assert(Code::ParseTree::getOp(pn) == Code::OP_SYMBOLIC_VAR);

    const size_t sym_id = Code::ParseTree::getFlag(pn);
    const std::string_view src = rsc.getSource(rsc.symbols()[sym_id]);

    return new Ast::Literal(Ast::KiCASExpr::fromSymbol(rsc.getCasContext(), src));
}

Ast::Expr* AstBuilder::convertParseNodeToExpr(ParseNodePtr pn) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_ADDITION: return buildAddition(pn);
        case Code::OP_CALL: return buildCall(pn);
        case Code::OP_DECIMAL_LITERAL: return buildDecimalLiteral(pn);
        case Code::OP_IDENTIFIER: return buildIdentifier(pn);
        case Code::OP_INTEGER_LITERAL: return buildIntegerLiteral(pn);
        case Code::OP_LAMBDA: return convertAlgorithmOrLambdaToExpr(pn);
        case Code::OP_MAYBE_MEMBER: return buildPotentialClassMember(pn);
        case Code::OP_SCIENTIFIC_LITERAL: return buildScientificLiteral(pn);
        case Code::OP_SCOPE_ACCESS: return buildScopeAccess(pn);
        case Code::OP_SYMBOLIC_VAR: return buildSymbolicDeclaration(pn);

        default:
            makeError(pn, Code::ErrorCode::UNRECOGNIZED_EXPR);
            return new Ast::Literal(new Ast::Float(0));
    }
}

void AstBuilder::buildAstFromParseTree() {
    rsc.ast_root = convertParseNodeToStmt(rsc.parse_tree.getRootPtr());
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    AstBuilder builder(*resources.get());
    builder.buildAstFromParseTree();

    // DO THIS - this depends on sorting out the compiler environment
    // resources->ast_root = resources->ast_root->compile();

    resources->is_final = true;  // Indicate local compilation has completed
}

}
