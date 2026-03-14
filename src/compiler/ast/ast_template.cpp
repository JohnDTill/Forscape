#include "ast_template.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Value* Value::call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const {
    runtime_env.terminateWithRuntimeError(
        Error(Code::ParseTree::getSelection(call_site_pn), Code::ErrorCode::NOT_CALLABLE));
}

Value*& Value::access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn) {
    runtime_env.terminateWithRuntimeError(
        Error(Code::ParseTree::getSelection(accessor_pn), Code::ErrorCode::NOT_A_SCOPE));
}

Value*& Expr::interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) {
    const Typeset::Selection& sel = Code::ParseTree::getSelection(pn);
    runtime_env.terminateWithRuntimeError(
                Error(Code::ParseTree::getSelection(pn), Code::ErrorCode::NON_LVALUE));
}

bool MemberInfo::isPublic() const noexcept {
    return symbol->use_level == 1;
}

}

}
