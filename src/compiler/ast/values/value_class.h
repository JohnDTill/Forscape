#ifndef FORSCAPE_VALUE_CLASS_H
#define FORSCAPE_VALUE_CLASS_H

#include <ast_template.h>

namespace Forscape {

class Symbol;

namespace Ast {

class Class : public Value {
private:
    FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo> member_map;

public:
    Class(const FORSCAPE_UNORDERED_MAP<std::string_view, MemberInfo>& member_map);
    void resolveInheritance(
        ProgramData& runtime_env,
        const std::vector<Class*>& parent_values,
        const std::vector<Typeset::Selection>& parent_selections);
    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;

    virtual Value* call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const override;

    const MemberInfo*  getMemberInfo(const std::string_view field_name) const noexcept;
    size_t numMembers() const noexcept;
};

}

}

#endif  // #define FORSCAPE_VALUE_CLASS_H
