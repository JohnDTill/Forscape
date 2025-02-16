#include "04_local_static_eval.h"

#include "forscape_parse_tree.h"

#include "../../../KiCAS2/src/ki_cas_2.h"

namespace Forscape {

LocalStaticEvaluator::LocalStaticEvaluator(Code::ParseTree& parse_tree, const std::vector<Symbol>& symbols)
    : parse_tree(parse_tree), symbols(symbols) {}

void LocalStaticEvaluator::eval(){
    KiCAS2::clear();  // Reset the CAS - the AST was reset in the main thread
    convertParseTreeToAST(parse_tree.root);
    // DO THIS: some eval
    ast.updateParseTree();
}

AstNode LocalStaticEvaluator::convertParseTreeToAST(ParseNode pn){
    if(pn == NONE) return NONE;

    // DO THIS: handle the value
    // This includes references to other modules, in a way which points to results of
    // stage 03 rather than recording results.
    const Code::Op op = parse_tree.getOp(pn);
    const size_t nargs = parse_tree.getNumArgs(pn);

    Value value = NONE;
    switch (op) {
        case Code::OP_INTEGER_LITERAL: value = ast.integer(parse_tree.strView(pn)); break;
        case Code::OP_DECIMAL_LITERAL: value = ast.decimal(parse_tree.strView(pn), parse_tree.getFlag(pn)); break;

        // Local symbols can be taken directly
        case Code::OP_IDENTIFIER: value = reinterpret_cast<size_t>(&symbols[parse_tree.getSymId(pn)]); break;

        // DO THIS: what about symbolic variables?

        // Global symbol data must point to stage 03 result
        // DO THIS
        case Code::OP_SCOPE_ACCESS: break;

        default: break;
    }

    //std::cout << *parse_tree.getPointer(pn) << std::endl;
    AstNode node = ast.addNode(op, parse_tree.getPointer(pn), value, nargs);
    for(size_t i = nargs; i-->0;) ast.setChild(node, convertParseTreeToAST(parse_tree.arg(pn, i)));

    return node;
}

}
