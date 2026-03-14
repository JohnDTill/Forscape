#include "value_class.h"

#include "forscape_program_data.h"
#include "type_algorithm.h"
#include "value_algorithm.h"
#include "value_object.h"

namespace Forscape {

namespace Ast {

Class::Class(const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map)
    : member_map(member_map) {
    for(auto& entry : this->member_map) entry.second.defining_class = this;
}

void Class::resolveInheritance(
        ProgramData& runtime_env,
        const std::vector<Class*>& parent_values,
        const std::vector<Typeset::Selection>& parent_selections) {
    for(size_t i = 0; i < parent_values.size(); i++){
        const Class* parent = parent_values[i];
        for(const auto& entry : parent->member_map){
            // DO THIS: this isn't adequate to detect inheritance cycles
            // inheritance cycles are generally okay, except that virtual methods don't have
            // a lowest implementation. But that should be fine. Maybe default warn for this.
            // if(entry.second.defining_class == this)
            //     runtime_env.terminateWithRuntimeError(Error(parent_selections[i], Code::INHERITANCE_CYCLE));

            const auto [it, success] = member_map.insert(entry);
            if(success){
                it->second.index = member_map.size() - 1;
                continue;
            }

            const MemberInfo& info = it->second;
            const bool member_already_defined_here = (info.defining_class == this);
            const bool member_is_from_inheritance_diamond =
                (info.defining_class == entry.second.defining_class);
            if(!member_already_defined_here && !member_is_from_inheritance_diamond){
                // DO THIS: should be configureable as warning
                runtime_env.terminateWithRuntimeError(Error(parent_selections[i], Code::INHERITANCE_SHADOWING));
            }

            // DO THIS: how to refer to classes explicitly?
        }
    }
}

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
        Value* init_val = initialiser->interpretValue(runtime_env);
        object->members[i] = init_val;
        if(init_val->type() == ALGORITHM_TYPE) debug_cast<Algorithm*>(init_val)->owning_object = object;
    }

    return object;
}

const MemberInfo* Class::getMemberInfo(const std::string_view field_name) const noexcept {
    const auto lookup = member_map.find(field_name);
    if(lookup == member_map.cend()) return nullptr;
    else return &lookup->second;
}

size_t Class::numMembers() const noexcept {
    return member_map.size();
}

}

}
