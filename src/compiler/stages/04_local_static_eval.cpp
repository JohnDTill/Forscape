#include "04_local_static_eval.h"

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
#include <value_float.h>

#include "forscape_settings_diff.h"

namespace Forscape {

struct LocalStaticData {
    size_t class_member_symbol_start = 0;
};

// Why do we need to make another AST on top of the CAS?
// The AST needs to point back to ParseNodes, and potentially to parent nodes. This is not conducive to memoisation.
// Therefore the CAS AST cannot represent the program.

// Why can't we re-use the ParseTree for the other non-memoised tree?
// An AST node has a type, whereas a ParseNode is generic... but that isn't convincing, because the AST is refinement typed.
// Encapsulation at the cost of more interfaces between systems

static void makeError(ParseNodePtr pn, Code::ErrorCode code, ModuleSharedResources* rsc) {
    const Typeset::Selection& sel = Code::ParseTree::getSelection(pn);
    Error error(sel, code);
    rsc->error_list.addError(error);

    if(rsc->first_error == nullptr) rsc->first_error = &rsc->error_list.getHead()->getError();
}

static Ast::Stmt* convertParseNodeToStmt(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data);
static Ast::Expr* convertParseNodeToExpr(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data);

std::vector<Ast::Stmt*> parseChildStatements(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
    std::vector<Ast::Stmt*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToStmt(child_pn, rsc, data);
    }

    return children;
}

std::vector<Ast::Expr*> parseChildExpressions(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
    std::vector<Ast::Expr*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToExpr(child_pn, rsc, data);
    }

    return children;
}

static Ast::Lambda* convertAlgorithmOrLambdaToExpr(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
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
            val_caps[i] = &rsc->symbol_table.symbols[val_cap_var_id];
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
        const Symbol* sym = &rsc->symbol_table.symbols[ref_cap_var_id];
        if(is_declared) ref_creations.push_back(sym);
        else ref_caps.push_back(sym);
    }

    rsc->settings.enterScope();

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
            Ast::Expr* default_arg_expr = convertParseNodeToExpr(default_arg_pn, rsc, data);
            default_args.push_back(default_arg_expr);

            child = Code::ParseTree::arg(child, 0);
        }else{
            assert(!begun_default_args);  // DO THIS: user error message
        }

        // Parse any type constraint
        if(Code::ParseTree::getOp(child) == Code::OP_IN){
            ParseNodePtr type_pn = Code::ParseTree::arg(child, 1);
            Ast::Expr* type_expr = convertParseNodeToExpr(type_pn, rsc, data);
            type_constraints[i] = type_expr;
        }else{
            type_constraints[i] = nullptr;
            // DO THIS: how to add Any type?
            //    I think types constraints need to be expressions?
            //    How do Types relate to Expressions and Values?
        }
    }

    Ast::Stmt* body = convertParseNodeToStmt(body_pn, rsc, data);

    rsc->settings.leaveScope();

    std::vector<const Symbol*> scope_vars;
    rsc->symbol_table.getScopeSymbols(pn, scope_vars);

    return new Ast::Lambda(
        rsc->module_id,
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

static Ast::ClassExpr* convertParseNodeToClass(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
    // The class has two responsibilities:
    // 1) Bind keywords to members
    // 2) Provide an implicit "this" in each method

    // Get member variables
    const size_t scope_index = Code::ParseTree::getFlag(pn);
    const auto& scopes = rsc->symbol_table.scope_segments;
    const size_t members_begin = scopes[scope_index].first_sym_index;

    FORSCAPE_UNORDERED_MAP<std::string_view, Ast::MemberInfo> class_member_map;

    // Add expressions to lookup parents later
    ParseNodePtr parents = Code::ParseTree::arg(pn, 0);
    std::vector<Ast::Expr*> parent_exprs;
    std::vector<Typeset::Selection> parent_selections;
    if(parents){
        parent_exprs = parseChildExpressions(parents, rsc, data);
        for(size_t i = 0; i < Code::ParseTree::numArgs(parents); i++){
            ParseNodePtr parent = Code::ParseTree::arg(parents, i);
            parent_selections.push_back(Code::ParseTree::getSelection(parent));
        }
    }

    // Get member initialisers
    const size_t old_class_member_symbol_start = data.class_member_symbol_start;
    data.class_member_symbol_start = members_begin;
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
                const Symbol& symbol = rsc->symbol_table.symbols[Code::ParseTree::getFlag(name)];
                const size_t local_index = rsc->symbol_table.getIndex(&symbol) - members_begin;
                Ast::Expr* initialiser = convertAlgorithmOrLambdaToExpr(member, rsc, data);
                const Ast::MemberInfo info(local_index, symbol, initialiser);
                class_member_map.insert({rsc->getSource(symbol), info});
            }
            break;

            case Code::OP_CLASS: {
                ParseNodePtr name = Code::ParseTree::arg(member, 2);
                if(Code::ParseTree::getOp(name) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc->symbol_table.symbols[Code::ParseTree::getFlag(name)];
                const size_t local_index = rsc->symbol_table.getIndex(&symbol) - members_begin;
                Ast::Expr* initialiser = convertParseNodeToClass(member, rsc, data);
                const Ast::MemberInfo info(local_index, symbol, initialiser);
                class_member_map.insert({rsc->getSource(symbol), info});
            }
            break;

            case Code::OP_ASSIGN:
            case Code::OP_EQUAL:{
                Ast::Expr* type_constraint = nullptr;
                ParseNodePtr lhs = Code::ParseTree::arg(member, 0);
                if(Code::ParseTree::getOp(lhs) == Code::OP_IN){
                    ParseNodePtr type_node = Code::ParseTree::arg(lhs, 1);
                    type_constraint = convertParseNodeToExpr(type_node, rsc, data);
                    lhs = Code::ParseTree::arg(lhs, 0);
                }

                if(Code::ParseTree::getOp(lhs) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc->symbol_table.symbols[Code::ParseTree::getFlag(lhs)];
                const size_t local_index = rsc->symbol_table.getIndex(&symbol) - members_begin;
                ParseNodePtr init_node = Code::ParseTree::arg(member, 1);
                Ast::Expr* initialiser = convertParseNodeToExpr(init_node, rsc, data);
                const Ast::MemberInfo info(local_index, symbol, initialiser, type_constraint);
                class_member_map.insert({rsc->getSource(symbol), info});
            }
            break;

            case Code::OP_IN:{
                ParseNodePtr type_node = Code::ParseTree::arg(member, 1);
                Ast::Expr* type_constraint = convertParseNodeToExpr(type_node, rsc, data);
                ParseNodePtr lhs = Code::ParseTree::arg(member, 0);

                if(Code::ParseTree::getOp(lhs) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc->symbol_table.symbols[Code::ParseTree::getFlag(lhs)];
                const size_t local_index = rsc->symbol_table.getIndex(&symbol) - members_begin;
                const Ast::MemberInfo info(local_index, symbol, nullptr, type_constraint);
                class_member_map.insert({rsc->getSource(symbol), info});
            }
            break;

            case Code::OP_IDENTIFIER: {
                if(Code::ParseTree::getOp(pn) != Code::OP_IDENTIFIER) break;
                const Symbol& symbol = rsc->symbol_table.symbols[Code::ParseTree::getFlag(pn)];
                const size_t local_index = rsc->symbol_table.getIndex(&symbol) - members_begin;
                const Ast::MemberInfo info(local_index, symbol);
                class_member_map.insert({rsc->getSource(symbol), info});
            }
            break;

            default:
                assert(rsc->first_error != nullptr);
                break;
        }
    }
    data.class_member_symbol_start = old_class_member_symbol_start;

    Ast::ClassExpr* class_expr = new Ast::ClassExpr(parent_exprs, parent_selections, class_member_map);

    return class_expr;
}

static Ast::Stmt* convertParseNodeToStmt(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_ASSIGN:
            return new Ast::Assign(
                Code::ParseTree::arg(pn, 0),
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc, data),
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 1), rsc, data));

        case Code::OP_ALGORITHM:
            return new Ast::Assign(
                Code::ParseTree::arg(pn, 4),
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 4), rsc, data),
                convertAlgorithmOrLambdaToExpr(pn, rsc, data));

        case Code::OP_BLOCK: return new Ast::Block(parseChildStatements(pn, rsc, data));

        // DO THIS: this is terrible
        case Code::OP_EXPR_STMT: return new Ast::Return(convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc, data));

        case Code::OP_FROM_IMPORT:
        case Code::OP_IMPORT: {
            ParseNodePtr file_ref = Code::ParseTree::arg(pn, 0);
            assert(Code::ParseTree::getOp(file_ref) == Code::OP_FILE_REF);
            const size_t module_id = Code::ParseTree::getFlag(file_ref);
            return new Ast::Import(module_id, pn);
        }

        case Code::OP_PRINT: return new Ast::Print(parseChildExpressions(pn, rsc, data));

        case Code::OP_RETURN: return new Ast::Return(convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc, data));

        case Code::OP_CLASS:{
            ParseNodePtr name_ptr = Code::ParseTree::arg(pn, 2);
            Ast::Expr* name = convertParseNodeToExpr(name_ptr, rsc, data);

            return new Ast::Assign(
                name_ptr,
                name,
                convertParseNodeToClass(pn, rsc, data));
        }

        case Code::OP_SETTINGS_UPDATE:
            rsc->settings.applyDiff(rsc->getSettingsDiff(pn));
            return new Ast::NoOp();

        case Code::OP_LEXICAL_SCOPE:{
            rsc->settings.enterScope();
            Ast::Stmt* stmt = new Ast::Block(parseChildStatements(pn, rsc, data));
            rsc->settings.leaveScope();
            return stmt;
        }

        default:
            makeError(pn, Code::ErrorCode::UNRECOGNIZED_STMT, rsc);
            return new Ast::NoOp();
    }
}

static Ast::Expr* convertParseNodeToExpr(ParseNodePtr pn, ModuleSharedResources* rsc, LocalStaticData& data) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_DECIMAL_LITERAL: return new Ast::Literal(new Ast::Float(Code::ParseTree::strView(pn)));

        case Code::OP_MAYBE_MEMBER:{
            const size_t sym_id = Code::ParseTree::getFlag(pn);
            return new Ast::ReadThisMemberFromField(
                rsc->getSource(rsc->symbols()[sym_id]), Code::ParseTree::getSelection(pn));
        }

        case Code::OP_IDENTIFIER: {
            const SymbolIndex index = Code::ParseTree::getFlag(pn);
            assert(index != NONE);
            const Symbol& sym = rsc->symbol_table.symbols[index];
            if(sym.declaration_closure_depth == CLASS_CLOSURE_DEPTH)
                return new Ast::ReadThisMember(rsc->getSource(sym));

            Ast::Expr* expr = new Ast::ReadVar(&sym);
            if(index < data.class_member_symbol_start)
                expr = new Ast::ReadThisMemberFromField(rsc->getSource(sym), sym.sel(), expr);
            return expr;
        }

        case Code::OP_LAMBDA: return convertAlgorithmOrLambdaToExpr(pn, rsc, data);

        case Code::OP_CALL:{
            Ast::Expr* l_value = convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc, data);

            const size_t num_positional_args = Code::ParseTree::getFlag(pn);
            std::vector<Ast::Expr*> positional_args;
            positional_args.resize(num_positional_args);
            for(size_t i = num_positional_args; i-->0;)
                positional_args[i] = convertParseNodeToExpr(Code::ParseTree::arg(pn, i+1), rsc, data);

            const size_t num_named_args = Code::ParseTree::numArgs(pn) - num_positional_args - 1;
            std::vector<std::pair<std::string_view, Ast::Expr*>> named_args;
            named_args.resize(num_named_args);
            for(size_t i = num_named_args; i-->0;){
                ParseNodePtr named_arg_pn = Code::ParseTree::arg(pn, i + 1 + num_positional_args);
                ParseNodePtr name_pn = Code::ParseTree::arg(named_arg_pn, 0);
                const std::string_view name = rsc->getSource(name_pn);
                Ast::Expr* arg_value = convertParseNodeToExpr(Code::ParseTree::arg(named_arg_pn, 1), rsc, data);
                named_args[i] = std::make_pair(name, arg_value);
            }

            return new Ast::Call(l_value, positional_args, named_args, pn);
        }

        case Code::OP_SCOPE_ACCESS: {
            Ast::Expr* lhs = convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc, data);
            // const std::string_view keyword = rsc->getSource(Code::ParseTree::arg(pn, 1));
            // DO THIS: this violates lifetimes.
            const std::string_view keyword = Code::ParseTree::getSelection(Code::ParseTree::arg(pn, 1)).strView();
            const Typeset::Selection& sel = Code::ParseTree::getSelection(pn);

            return new Ast::ReadField(lhs, pn, keyword, sel);
        }

        default:
            makeError(pn, Code::ErrorCode::UNRECOGNIZED_EXPR, rsc);
            return new Ast::Literal(new Ast::Float(0));
    }
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    LocalStaticData data;

    resources->ast_root = debug_cast<Ast::Stmt*>(
        convertParseNodeToStmt(resources->parse_tree.getRootPtr(), resources.get(), data));

    // DO THIS - any computation after building the AST

    resources->is_final = true;  // Indicate local compilation has completed
}

}
