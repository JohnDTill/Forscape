#ifndef FORSCAPE_TOKEN_H
#define FORSCAPE_TOKEN_H

#include "tokentypes_tokentype.h"
#include "typeset_selection.h"

namespace Forscape {

struct Token {
    Typeset::Selection sel;
    TokenTypes::TokenType type = TokenTypes::SCANNER_ERROR;
    ParseNode pn = nullptr;
    size_t flag = NONE;

    Token(const Typeset::Selection& sel, TokenTypes::TokenType type) noexcept
        : sel(sel), type(type) {}
    Token(const Typeset::Selection& sel, TokenTypes::TokenType type, ParseNode pn) noexcept
        : sel(sel), type(type), pn(pn) {}
    Token() noexcept = default;
};

}

#endif  // FORSCAPE_TOKEN_H
