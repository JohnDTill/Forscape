#ifndef FORSCAPE_VALUE_CLASS_H
#define FORSCAPE_VALUE_CLASS_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class Class : public Value {
private:
    FORSCAPE_UNORDERED_MAP<std::string_view, Symbol*> members;

public:
    Class(FORSCAPE_UNORDERED_MAP<std::string_view, Symbol*>& members);
    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual const Value* call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const override;

    size_t getMemberIndex(const std::string_view field_name);
};

}

}

#endif  // #define FORSCAPE_VALUE_CLASS_H
