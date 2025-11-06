#include "forscape_runtime_keyword_matcher.h"

namespace Forscape {

KeywordId KeywordMatcher::memoiseKeyword(std::string_view str) {
    const auto [it, success] = memoised_identifiers.insert({str, parameter_info.size()});
    if(success) parameter_info.push_back(ParameterInfo());

    return it->second;
}

void KeywordMatcher::setParameter(KeywordId param_id, Ast::Expr* expr) noexcept {
    assert(param_id < parameter_info.size());
    parameter_info[param_id].expr = expr;
}

void KeywordMatcher::clearParameter(KeywordId param_id) noexcept {
    assert(param_id < parameter_info.size());
    parameter_info[param_id].expr = nullptr;
}

bool KeywordMatcher::initialiseParameter(KeywordId param_id, Ast::Expr* expr) noexcept {
    assert(param_id < parameter_info.size());
    Ast::Expr*& dest = parameter_info[param_id].expr;
    if(dest != nullptr) return false;

    dest = expr;

    return true;
}

bool KeywordMatcher::removeParameter(KeywordId param_id, Ast::Expr*& expr_removed) noexcept {
    assert(param_id < parameter_info.size());
    Ast::Expr*& dest = parameter_info[param_id].expr;
    expr_removed = dest;
    dest = nullptr;

    return (expr_removed != nullptr);
}

bool KeywordMatcher::hasValue(KeywordId param_id) const noexcept {
    assert(param_id < parameter_info.size());
    return parameter_info[param_id].expr != nullptr;
}

}
