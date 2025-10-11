#include "04_local_static_eval.h"

#include <expr_literal.h>
#include <stmt_body.h>
#include <stmt_print.h>
#include <value_float.h>

namespace Forscape {

// Why do we need to make another AST on top of the CAS?
// The AST needs to point back to ParseNodes, and potentially to parent nodes. This is not conducive to memoisation.
// Therefore the CAS AST cannot represent the program.

// Why can't we re-use the ParseTree for the other non-memoised tree?
// An AST node has a type, whereas a ParseNode is generic... but that isn't convincing, because the AST is refinement typed.
// Encapsulation at the cost of more interfaces between systems

static Ast::AstNode* convertParseNodeToAstNode(ParseNodePtr pn) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    Ast::Stmt* ast_node = nullptr;
    switch (op) {
        case Code::OP_BLOCK: ast_node = new Ast::Body(); break;
        case Code::OP_PRINT: ast_node = new Ast::Print(); break;
        case Code::OP_DECIMAL_LITERAL: return new Ast::Literal(new Ast::Float(Code::ParseTree::strView(pn)));
        default:
            std::cout << "Parse node of type " << op << " is not handled." << std::endl;
            assert(false);
    }

    const size_t num_children = Code::ParseTree::numArgs(pn);
    ast_node->children.resize(num_children);
    for(size_t i = 0; i < num_children; i++){
        ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
        assert(child_pn != nullptr);
        ast_node->children[i] = convertParseNodeToAstNode(child_pn);
    }

    return ast_node;
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    resources->ast_root = debug_cast<Ast::Stmt*>(convertParseNodeToAstNode(resources->parse_tree.getRootPtr()));
    resources->ast_root->compile();

    // DO THIS - any computation after building the AST

    resources->is_final = true;  // Indicate local compilation has completed
}

}
