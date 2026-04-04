#include "04_local_static_eval.h"

#include "forscape_ast_printer.h"
#include "forscape_compiler.h"
#include "ki_cas_native_integer.h"
#include "ki_cas_big_num_wrapper.h"

namespace Forscape {

class AstBuilder {
private:
    const Code::ParseTree& parse_tree;
    AbstractSyntaxTree& ast;
    const ModuleSharedResources& rsc;
    Compiler& compiler;

    std::vector<AstNodeIndex> children;

public:
    AstBuilder(AbstractSyntaxTree& ast, const ModuleSharedResources& rsc, Compiler& compiler) noexcept
        : parse_tree(rsc.parse_tree), ast(ast), rsc(rsc), compiler(compiler) {}
    void build();

private:
    AstNodeIndex buildStmt(ParseNodePtr pn);
    AstNodeIndex buildExpr(ParseNodePtr pn);
    AstNodeIndex buildExprNoQueue(ParseNodePtr pn);

    AstNodeIndex buildNaryStmts(AstOp op, ParseNodePtr pn);
    AstNodeIndex buildNaryExprs(AstOp op, ParseNodePtr pn);

    AstNodeIndex buildInteger(ParseNodePtr pn);
};

void AstBuilder::build() {
    ast.root = buildStmt(parse_tree.getRootPtr());
}

AstNodeIndex AstBuilder::buildStmt(ParseNodePtr pn) {
    switch (Code::ParseTree::getOp(pn)) {
        case Code::OP_BLOCK: return buildNaryStmts(AST_BLOCK, pn);
        case Code::OP_PRINT: return buildNaryExprs(AST_PRINT, pn);
        default: assert(false); // TODO: error
    }
}

AstNodeIndex AstBuilder::buildExprNoQueue(ParseNodePtr pn) {
    switch(Code::ParseTree::getOp(pn)){
        case Code::OP_ADDITION: return buildNaryExprs(AST_ADD, pn);
        case Code::OP_INTEGER_LITERAL: return buildInteger(pn);
        default: assert(false); // TODO: error
    }
}

AstNodeIndex AstBuilder::buildExpr(ParseNodePtr pn) {
    AstNodeIndex node_index = buildExprNoQueue(pn);
    compiler.queueNode(node_index);
    return node_index;
}

AstNodeIndex AstBuilder::buildNaryStmts(AstOp op, ParseNodePtr pn) {
    const size_t nargs = Code::ParseTree::numArgs(pn);
    const size_t buffer_offset = children.size();
    children.resize(children.size() + nargs);
    for(size_t i = 0; i < nargs; i++) children[i] = buildStmt(Code::ParseTree::arg(pn, i));

    AstNodeIndex index = ast.addNode(AstNodeMemory(op, nargs, &children[buffer_offset]));
    children.resize(buffer_offset);

    return index;
}

AstNodeIndex AstBuilder::buildNaryExprs(AstOp op, ParseNodePtr pn) {
    const size_t nargs = Code::ParseTree::numArgs(pn);
    const size_t buffer_offset = children.size();
    children.resize(children.size() + nargs);
    for(size_t i = 0; i < nargs; i++)
        children[buffer_offset + i] = buildExpr(Code::ParseTree::arg(pn, i));

    AstNodeIndex index = ast.addNode(AstNodeMemory(op, nargs, &children[buffer_offset]));
    children.resize(buffer_offset);

    Code::ParseTree::setAstNode(pn, index);

    return index;
}

AstNodeIndex AstBuilder::buildInteger(ParseNodePtr pn) {
    std::string_view str = rsc.getSource(pn);

    size_t val;
    if(KiCAS2::ckd_str2int(&val, str) == false){
        AstNodeIndex ast_node = ast.addInteger(val, pn);
        Code::ParseTree::setAstNode(pn, ast_node);
        return ast_node;
    }else{
        assert(false);  // TODO: big ints
        return NONE;
    }
}

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    Compiler compiler(*resources.get());

    // DO THIS - this depends on sorting out the compiler environment
    // resources->ast_root = resources->ast_root->compile();
    // AstBuilder(resources->ast, *resources.get()).build();
    AstBuilder builder(resources->ast, *resources.get(), compiler);
    builder.build();

    std::string out;
    AstPrinter(out, resources->ast).print();
    std::cout << "Built AST:\n" << out << std::endl;

    compiler.compile();

    // Type checking
    // build a list of constraints
    // iterate the type constraints

    // Constant evaluation

    resources->is_final = true;  // Indicate local compilation has completed
}

}
