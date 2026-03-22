#include "forscape_ast_printer.h"

#include "forscape_ast.h"

namespace Forscape {

AstPrinter::AstPrinter(std::string& out, const AbstractSyntaxTree& ast) noexcept
    : out(out), ast(ast) {}

void AstPrinter::print() {
    printStmt(ast.root);
}

void AstPrinter::printIndent() const {
    const size_t prior_size = out.size();
    out.resize(prior_size + 4*indent_level);
    std::fill(out.begin()+prior_size, out.end(), ' ');
}

void AstPrinter::printStmt(AstNode node) {
    printIndent();

    switch(ast.getNodeType(node)){
        case AST_BLOCK: printBlock(node); break;
        case AST_PRINT: printPrintStmt(node); break;
        default: assert(false);  // Unimplemented or invalid node type
    }

    out += '\n';
}

void AstPrinter::printExpr(AstNode node, Precedence parent_precendence) {
    switch(ast.getNodeType(node)){
        case AST_ADD:
        case AST_ADD_SCALAR:
            printAdd(node, parent_precendence); break;
        case AST_NATIVE_POS_INT: out += std::to_string(ast.nativePosInt(node)); break;
    default: assert(false);  // Unimplemented or invalid node type
    }
}

void AstPrinter::printNaryExpr(std::string_view join_str, AstNode node, Precedence parent_precendence) {
    const size_t nargs = ast.getNumArgs(node);
    assert(nargs > 0);
    printExpr(ast.getArg(node, 0), parent_precendence);
    for(size_t i = 1; i < ast.getNumArgs(node); i++){
        out += join_str;
        printExpr(ast.getArg(node, i), parent_precendence);
    }
}

void AstPrinter::printAdd(AstNode node, Precedence parent_precendence) {
    assert(ast.getNodeType(node) == AST_ADD || ast.getNodeType(node) == AST_ADD_SCALAR);

    const bool is_grouping_needed = (parent_precendence < PREC_ADD);
    if(is_grouping_needed) out += '(';
    printNaryExpr(" + ", node, PREC_ADD);
    if(is_grouping_needed) out += ')';
}

void AstPrinter::printBlock(AstNode node) {
    assert(ast.getNodeType(node) == AST_BLOCK);

    out += '{';
    out += '\n';
    indent_level++;

    for(size_t i = 0; i < ast.getNumArgs(node); i++) printStmt(ast.getArg(node, i));

    indent_level--;
    printIndent();
    out += '}';
}

void AstPrinter::printPrintStmt(AstNode node) {
    assert(ast.getNodeType(node) == AST_PRINT);

    out += "print(";
    for(size_t i = 0; i < ast.getNumArgs(node); i++) printExpr(ast.getArg(node, i));
    out += ')';
}

}  // namespace Forscape
