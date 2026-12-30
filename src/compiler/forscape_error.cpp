#include "forscape_error.h"

#include "forscape_code_model.h"

namespace Forscape {

Error::Error(const Typeset::Selection& sel, Code::ErrorCode code) noexcept
    : sel(sel), code(code) {}

Error::Error(const Typeset::Selection& sel, const std::string& msg) noexcept
    : sel(sel), code(Code::ADVANCED_ERROR), msg(msg){}

std::string_view Error::getMessage() const noexcept {
    switch (code) {
        case Code::ADVANCED_ERROR: return msg;
        case Code::EXPECTED_TOKEN:
            switch(flag){
                case TokenTypes::COLON: return "Expected ':'";
                case TokenTypes::COMMA: return "Expected ','";
                case TokenTypes::EQUALS: return "Expected '='";
                case TokenTypes::GREATER: return "Expected '>'";
                case TokenTypes::RIGHTBRACE: return "Expected ']'";
                case TokenTypes::RIGHTBRACKET: return "Expected '}'";
                case TokenTypes::RIGHTPAREN: return "Expected ')'";
                case TokenTypes::SEMICOLON: return "Expected ';'";
                default: return "Unexpected token";
            }
        default: return Code::getMessage(code);
    }
}

void Error::populateContextMenu(QMenu& menu) const{
    switch(code){
        case Code::TRANSPOSE_T: CodeAction::setupFixitTransposeT(menu, *this); break;
        case Code::LEADING_DECIMAL: CodeAction::setupFixitLeadingDecimal(menu, *this); break;
        case Code::SHADOWING_VAR: CodeAction::setupShadowedGoto(menu, (this+1)->sel); break;
        case Code::SHADOWED_VAR: CodeAction::setupShadowingGoto(menu, (this-1)->sel); break;
        default: break;
    }
}


}
