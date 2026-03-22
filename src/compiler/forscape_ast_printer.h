#ifndef FORSCAPE_AST_PRINTER_H
#define FORSCAPE_AST_PRINTER_H

#include <string>

namespace Forscape {

class AbstractSyntaxTree;
typedef size_t AstNode;

class AstPrinter {
private:
    enum Precedence {
        PREC_ADD = 0,
        PREC_MUL = 1,
        PREC_NONE = 1,
    };

public:
    AstPrinter(std::string& out, const AbstractSyntaxTree& ast) noexcept;
    void print();

private:
    void printIndent() const;
    void printStmt(AstNode node);
    void printExpr(AstNode node, Precedence parent_precendence = PREC_NONE);

    void printNaryExpr(std::string_view join_str, AstNode node, Precedence parent_precendence);

    void printAdd(AstNode node, Precedence parent_precendence);
    void printBlock(AstNode node);
    void printPrintStmt(AstNode node);

    std::string& out;
    const AbstractSyntaxTree& ast;
    size_t indent_level = 0;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_AST_PRINTER_H
