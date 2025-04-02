#include "04_local_static_eval.h"

namespace Forscape {

// Why do we need to make another AST on top of the CAS?
// The AST needs to point back to ParseNodes, and potentially to parent nodes. This is not conducive to memoisation.
// Therefore the CAS AST cannot represent the program.

// Why can't we re-use the ParseTree for the other non-memoised tree?
// An AST node has a type, whereas a ParseNode is generic... but that isn't convincing, because the AST is refinement typed.
// Encapsulation at the cost of more interfaces between systems

static AstNode traverseParseNode(AbstractSyntaxTree& ast, ParseNodePtr pn) {
    const Code::Op op = Code::ParseTree::getOp(pn);
    switch (op) {
        case Code::OP_INTEGER_LITERAL: return ast.integer(ModuleSharedResources::getSource(pn));
        case Code::OP_DECIMAL_LITERAL: return ast.decimal(ModuleSharedResources::getSource(pn));
        case Code::OP_SCIENTIFIC_LITERAL: return ast.scientific(ModuleSharedResources::getSource(pn));

        // DO THIS: what's the deal with variables? What's the deal with external references?

        default:
            const size_t num_children = Code::ParseTree::numArgs(pn);
            AstNode node = ast.addNode(
                op, pn, NONE, num_children);
            for(size_t i = 0; i < num_children; i++){
                ParseNodePtr child_pn = Code::ParseTree::arg(pn, i);
                if(child_pn == nullptr) continue;
                AstNode child_ast_node = traverseParseNode(ast, child_pn);
                ast.setChild(node, i, child_ast_node);
            }

            return node;
    }
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    traverseParseNode(resources->abstract_syntax_tree, resources->parse_tree.getRootPtr());
    resources->is_final = true;  // Indicate local compilation has completed
}

}
