#include "04_local_static_eval.h"

#include <expr_call.h>
#include <expr_literal.h>
#include <expr_read_var.h>
#include <stmt_assign.h>
#include <stmt_block.h>
#include <stmt_import.h>
#include <stmt_no_op.h>
#include <stmt_print.h>
#include <value_algorithm.h>
#include <value_float.h>

namespace Forscape {

// Why do we need to make another AST on top of the CAS?
// The AST needs to point back to ParseNodes, and potentially to parent nodes. This is not conducive to memoisation.
// Therefore the CAS AST cannot represent the program.

// Why can't we re-use the ParseTree for the other non-memoised tree?
// An AST node has a type, whereas a ParseNode is generic... but that isn't convincing, because the AST is refinement typed.
// Encapsulation at the cost of more interfaces between systems

static Ast::Stmt* convertParseNodeToStmt(ParseNodePtr pn, ModuleSharedResources* rsc);
static Ast::Expr* convertParseNodeToExpr(ParseNodePtr pn, ModuleSharedResources* rsc);

std::vector<Ast::Stmt*> parseChildStatements(ParseNodePtr pn, ModuleSharedResources* rsc) {
    std::vector<Ast::Stmt*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToStmt(child_pn, rsc);
    }

    return children;
}

std::vector<Ast::Expr*> parseChildExpressions(ParseNodePtr pn, ModuleSharedResources* rsc) {
    std::vector<Ast::Expr*> children;

    const size_t num_children = Code::ParseTree::numArgs(pn);
    children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        children[i] = convertParseNodeToExpr(child_pn, rsc);
    }

    return children;
}

static Ast::Stmt* convertParseNodeToStmt(ParseNodePtr pn, ModuleSharedResources* rsc) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    Ast::Stmt* ast_node = nullptr;
    switch (op) {
        case Code::OP_BLOCK: ast_node = new Ast::Block(parseChildStatements(pn, rsc)); break;
        case Code::OP_PRINT: ast_node = new Ast::Print(parseChildExpressions(pn, rsc)); break;

        case Code::OP_ASSIGN:
            return new Ast::Assign(
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc),
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 1), rsc));

        case Code::OP_ALGORITHM: {
            Ast::Stmt* body = convertParseNodeToStmt(Code::ParseTree::arg(pn, 1), rsc);

            // DO THIS: get arguments workings
            Ast::Value* value = new Ast::Algorithm(
                debug_cast<Ast::Stmt*>(body), {}, {}, {});

            Ast::Expr* alg_lit = new Ast::Literal(value);

            return new Ast::Assign(
                convertParseNodeToExpr(Code::ParseTree::arg(pn, 0), rsc),
                alg_lit);
        }

        case Code::OP_FROM_IMPORT:
        case Code::OP_IMPORT: {
            ParseNodePtr file_ref = Code::ParseTree::arg(pn, 0);
            assert(Code::ParseTree::getOp(file_ref) == Code::OP_FILE_REF);
            const ModuleSharedResources* module = reinterpret_cast<ModuleSharedResources*>(
                Code::ParseTree::getFlag(file_ref));
            return new Ast::Import(module);
        }

        default:
            std::cout << "Parse node of type " << op << " is not handled." << std::endl;
            assert(false);
    }

    return ast_node;
}

static Ast::Expr* convertParseNodeToExpr(ParseNodePtr pn, ModuleSharedResources* rsc) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_DECIMAL_LITERAL: return new Ast::Literal(new Ast::Float(Code::ParseTree::strView(pn)));

        case Code::OP_IDENTIFIER: {
            // DO THIS: what do you do if the symbol was imported?
            const SymbolIndex index = Code::ParseTree::getFlag(pn);
            assert(index != NONE);
            return new Ast::ReadVar(&rsc->symbol_table.symbols[index]);

            // DO THIS: you cannot modify the module shared resources during whole-program execution,
            // so Symbols are currently handled incorrectly!
            // Using a dictionary for Symbols here seems tragic- there has to be a better
            // way to maintain thread-safety.

            // Anyway, you're going to communicate information back to the GUI. How does that work?
        }

        case Code::OP_CALL:
            // DO THIS

        case Code::OP_SCOPE_ACCESS:
            // DO THIS

        default:
            std::cout << "Parse node of type " << op << " is not handled." << std::endl;
            assert(false);
    }
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    resources->ast_root = debug_cast<Ast::Stmt*>(
        convertParseNodeToStmt(resources->parse_tree.getRootPtr(), resources.get()));

    // DO THIS - any computation after building the AST

    resources->is_final = true;  // Indicate local compilation has completed
}

}
