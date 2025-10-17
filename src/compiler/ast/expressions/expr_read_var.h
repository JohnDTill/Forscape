#ifndef FORSCAPE_EXPR_READ_VAR_H
#define FORSCAPE_EXPR_READ_VAR_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class ReadVar : public Expr {
private:
    const size_t module_id;
    const size_t symbol_id;

public:
    ReadVar(size_t module_id, size_t symbol_id) noexcept;
    virtual const Value* evaluate(ProgramData& runtime_env) override;
    virtual const Value*& getLValue(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_EXPR_READ_VAR_H
