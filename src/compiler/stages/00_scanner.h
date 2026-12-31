#ifndef FORSCAPE_SCANNER_H
#define FORSCAPE_SCANNER_H

#include "code_error_types.h"
#include <tokentypes_tokentype.h>
#include "typeset_controller.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

class Scanner {
private:
    CodeModel& code_model;
    Typeset::Controller controller;

    // EVENTUALLY: look at keyword perfect hashing
public:
    static FORSCAPE_STATIC_MAP<std::string_view, TokenTypes::TokenType> keywords;

public:
    Scanner(CodeModel& code_model) noexcept;
    void scan() alloc_except;

private:
    void scanToken() alloc_except;
    void scanString() alloc_except;
    void forwardSlash() alloc_except;
    void comment() alloc_except;
    void createToken(TokenTypes::TokenType type) alloc_except;
    void createIdentifier();
    void scanNumber() alloc_except;
    void checkForScientificNotationInDecimal();
    void checkForScientificNotationInInteger();
    void period() alloc_except;
    void scanKeywordOrIdentifier() alloc_except;
    void unrecognizedSymbol() alloc_except;
    void scanConstruct(TokenTypes::TokenType type) alloc_except;
    void close() alloc_except;
    void newline() alloc_except;
    void scanFilePath() alloc_except;
    void error(Code::ErrorCode error_code);
};

}

#endif  // FORSCAPE_SCANNER_H
