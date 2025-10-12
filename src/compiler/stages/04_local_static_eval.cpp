#include "04_local_static_eval.h"

#include <expr_call.h>
#include <expr_literal.h>
#include <expr_read_var.h>
#include <stmt_assign.h>
#include <stmt_body.h>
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

static Ast::AstNode* convertParseNodeToAstNode(ParseNodePtr pn, ModuleSharedResources* rsc) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    Ast::Stmt* ast_node = nullptr;
    switch (op) {
        case Code::OP_BLOCK: ast_node = new Ast::Body(); break;
        case Code::OP_PRINT: ast_node = new Ast::Print(); break;
        case Code::OP_DECIMAL_LITERAL: return new Ast::Literal(new Ast::Float(Code::ParseTree::strView(pn)));

        case Code::OP_ASSIGN:
            return new Ast::Assign(
                convertParseNodeToAstNode(Code::ParseTree::arg(pn, 0), rsc),
                convertParseNodeToAstNode(Code::ParseTree::arg(pn, 1), rsc));

        case Code::OP_IDENTIFIER: {
            const SymbolIndex index = Code::ParseTree::getFlag(pn);
            assert(index != NONE);
            return new Ast::ReadVar(&rsc->symbol_table.symbols[index]);
        }

        case Code::OP_ALGORITHM: {
            Ast::AstNode* body = convertParseNodeToAstNode(Code::ParseTree::arg(pn, 1), rsc);

            // DO THIS: get arguments workings
            Ast::Value* value = new Ast::Algorithm(
                debug_cast<Ast::Stmt*>(body), {}, {}, {});

            Ast::Expr* alg_lit = new Ast::Literal(value);

            return new Ast::Assign(
                convertParseNodeToAstNode(Code::ParseTree::arg(pn, 0), rsc),
                alg_lit);
        }

        case Code::OP_CALL:
            // DO THIS

        default:
            std::cout << "Parse node of type " << op << " is not handled." << std::endl;
            assert(false);
    }

    const size_t num_children = Code::ParseTree::numArgs(pn);
    ast_node->children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        ast_node->children[i] = convertParseNodeToAstNode(child_pn, rsc);
    }

    return ast_node;
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    resources->ast_root = debug_cast<Ast::Stmt*>(
        convertParseNodeToAstNode(resources->parse_tree.getRootPtr(), resources.get()));
    resources->ast_root->compile();

    // DO THIS - any computation after building the AST

    resources->is_final = true;  // Indicate local compilation has completed
}

}
