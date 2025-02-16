#ifndef LOCAL_STATIC_EVAL_H
#define LOCAL_STATIC_EVAL_H

// DO THIS
// - Turn the parse tree to some AST, while evaluating it
// - Collect information for the IDE in a thread-safe manner
//   - Gated on completion?

#include "forscape_abstract_syntax_tree.h"
#include <forscape_common.h>
#include "forscape_symbol.h"

namespace Forscape {

class LocalStaticEvaluator {
private:
    Code::ParseTree& parse_tree;
    const std::vector<Symbol*>& symbols;

public:
    AbstractSyntaxTree ast;

public:
    LocalStaticEvaluator(Code::ParseTree& parse_tree, const std::vector<Symbol*>& symbols);
    void eval();

private:
    AstNode convertParseTreeToAST(ParseNode pn);
};

}

#endif  // #define LOCAL_STATIC_EVAL_H
