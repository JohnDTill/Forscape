#include "00_scanner.h"

#include "../forscape_code_model.h"

#include "code_error_types.h"
#include "construct_codes.h"
#include "forscape_unicode.h"
#include "token_tokentype.h"

namespace Forscape {

using namespace Token;

FORSCAPE_STATIC_MAP<std::string_view, Token::TokenType> Scanner::keywords
    = {FORSCAPE_KEYWORD_MAP};

Scanner::Scanner(CodeModel& code_model) noexcept
    : code_model(code_model) {}

void Scanner::scan() noexcept {
    controller = Typeset::Controller(&code_model.source_file_document);
    controller.moveToStartOfDocument();
    assert(controller.atStart());
    while(!controller.atEnd()) scanToken();
}

void Scanner::scanToken() noexcept {
    controller.skipWhitespace();

    //EVENTUALLY: look at symbol perfect hashing
    switch (controller.scan()) {
        FORSCAPE_SCANNER_CASES
        case SCANNER_NUMBER_END_CONSTRUCT: close(); break;
        case '\n': newline(); break;
        case '\0': break;
        default: unrecognizedSymbol();
    }
}

void Scanner::scanString() noexcept {
    if(controller.selectToStringEnd()) createToken(STRING);
    else error(Code::UNTERMINATED_STRING);
}

void Scanner::forwardSlash() noexcept {
    if(controller.peek('/')) comment();
    else createToken(FORWARDSLASH);
}

void Scanner::comment() noexcept {
    controller.selectEndOfLine();
    createToken(COMMENT);

    // The comment token includes any newline; comment is a terminator
    controller.consolidateToActive();
    controller.moveToNextChar();
}

void Scanner::createToken(Token::TokenType type) noexcept {
    const Typeset::Selection sel = controller.selection();
    code_model.linkTextToToken(sel);
    code_model.tokens.push_back(CodeModel::Token(sel, type));
}

void Scanner::scanNumber() noexcept {
    controller.selectToNumberEnd();
    createToken(INTEGER);
}

void Scanner::scanKeywordOrIdentifier() noexcept {
    controller.selectToIdentifierEnd();

    auto lookup = keywords.find(controller.selectedFlatText());
    if(lookup == keywords.end()){
        createToken(IDENTIFIER);
    }else{
        TokenType type = lookup->second;
        createToken(type);

        //Handle special scanning for file paths here
        if(type == IMPORT){
            scanFilePath();
        }else if(type == FROM){
            scanFilePath();
            controller.skipWhitespace();
            controller.selectToIdentifierEnd();
            if(controller.selection().strView() == "import")
                createToken(IMPORT);
        }
    }
}

void Scanner::unrecognizedSymbol() noexcept {
    controller.consolidateToAnchor();
    controller.selectNextChar();
    error(Code::UNRECOGNIZED_SYMBOL);
}

void Scanner::scanConstruct(TokenType type) noexcept {
    const Typeset::Selection sel = controller.selection();
    code_model.linkConstructToToken(sel);
    code_model.tokens.push_back(CodeModel::Token(sel, type));
    controller.consolidateToAnchor();
    controller.moveToNextChar();
}

void Scanner::close() noexcept {
    controller.consolidateToActive();
    code_model.tokens.push_back(CodeModel::Token(controller.selection(), ARGCLOSE));
}

void Scanner::newline() noexcept {
    createToken(NEWLINE);
}

void Scanner::scanFilePath() noexcept {
    controller.skipWhitespace();
    controller.selectToPathEnd();
    if(Module* module = code_model.import(controller.selection())){
        createToken(FILEPATH);
        code_model.tokens.back().flag = reinterpret_cast<size_t>(module);
    }else{
        createToken(SCANNER_ERROR);
    }
}

void Scanner::error(ErrorCode error_code) {
    createToken(SCANNER_ERROR);
    code_model.tokens.back().flag = code_model.errors.size();
    code_model.error(controller.selection(), error_code);
}

}
