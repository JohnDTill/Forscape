#ifndef FORSCAPE_RUNTIME_KEYWORD_MATCHER_H
#define FORSCAPE_RUNTIME_KEYWORD_MATCHER_H

#include "ast_template.h"
#include <forscape_common.h>

namespace Forscape {

typedef size_t KeywordId;

class KeywordMatcher {
public:
    KeywordId memoiseKeyword(std::string_view str);
    void setParameter(KeywordId param_id, Ast::Expr* expr) noexcept;
    void clearParameter(KeywordId param_id) noexcept;
    bool initialiseParameter(KeywordId param_id, Ast::Expr* expr) noexcept;
    bool removeParameter(KeywordId param_id, Ast::Expr*& expr_removed) noexcept;
    bool hasValue(KeywordId param_id) const noexcept;

private:
    struct ParameterInfo {
        Ast::Expr* expr DEBUG_INIT_NULLPTR;
    };

    FORSCAPE_UNORDERED_MAP<std::string_view, KeywordId> memoised_identifiers;
    std::vector<ParameterInfo> parameter_info;
};

}

#endif  // #define FORSCAPE_RUNTIME_KEYWORD_MATCHER_H
