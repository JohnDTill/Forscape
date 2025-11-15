#include "value_class.h"

#include "value_object.h"

namespace Forscape {

namespace Ast {

Class::Class(phmap::flat_hash_map<std::string_view, Symbol*>& members)
    : members(members) {}

Type* Class::type() const noexcept {
    return nullptr;  // DO THIS
}

void Class::toString(std::string& out) const noexcept {
    out += "class";  // DO THIS
}

const Value* Class::call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const {
    // DO THIS: support constructors
    assert(positional_args.empty() && named_args.empty());

    return new Object(*this);
}

}

}
