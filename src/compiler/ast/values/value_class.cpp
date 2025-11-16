#include "value_class.h"

#include "type_algorithm.h"
#include "value_algorithm.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

Class::Class(const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map)
    : member_map(member_map) {}

Type* Class::type() const noexcept {
    return nullptr;  // DO THIS
}

void Class::toString(std::string& out) const noexcept {
    out += "class";  // DO THIS
}

Value* Class::call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const {
    // DO THIS: support constructors
    assert(positional_args.empty() && named_args.empty());

    Object* object = new Object(*this);
    std::vector<Expr*> initialisers(member_map.size(), nullptr);
    for(const auto& entry : member_map) initialisers[entry.second.index] = entry.second.initialiser;

    object->members.resize(member_map.size());
    for(size_t i = 0; i < object->members.size(); i++){
        Expr* initialiser = initialisers[i];
        if(!initialiser) continue;
        Value* init_val = initialiser->evaluate(runtime_env);
        object->members[i] = init_val;
        if(init_val->type() == ALGORITHM_TYPE) debug_cast<Algorithm*>(init_val)->owning_object = object;
    }

    return object;
}

MemberIndex Class::getMemberIndex(const std::string_view field_name) const noexcept {
    const auto lookup = member_map.find(field_name);
    if(lookup == member_map.cend()) return NONE;
    else return lookup->second.index;
}

size_t Class::numMembers() const noexcept {
    return member_map.size();
}

}

}
