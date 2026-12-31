#include "00_scanner.h"

#include "../forscape_code_model.h"

#include "code_error_types.h"
#include "construct_codes.h"
#include "forscape_unicode.h"

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

using namespace TokenTypes;

FORSCAPE_STATIC_MAP<std::string_view, TokenType> Scanner::keywords
    = {FORSCAPE_KEYWORD_MAP};

Scanner::Scanner(CodeModel& code_model) noexcept
    : code_model(code_model) {}

void Scanner::scan() noexcept {
    controller = Typeset::Controller(&code_model.source_file_document);
    controller.moveToStartOfDocument();
    assert(controller.atStart());
    while(!controller.atEnd()) scanToken();

    controller.moveToEndOfDocument();
    const Typeset::Selection sel = controller.selection();
    code_model.tokens.push_back(Token(sel, ENDOFFILE));
    code_model.tokens.push_back(Token(sel, ENDOFFILE));
}

void Scanner::scanToken() noexcept {
    controller.skipWhitespace();

    //EVENTUALLY: look at symbol perfect hashing
    switch (controller.scan()) {
        FORSCAPE_SCANNER_CASES
        case SCANNER_NUMBER_END_CONSTRUCT: close(); break;
        case '\n': newline(); break;
        case '.': period(); break;
        case '\0': break;
        default: unrecognizedSymbol();
    }
}

void Scanner::scanString() noexcept {
    const bool terminated = controller.selectToStringEnd();
    controller.formatString();
    if(terminated) createToken(controller.isTextSelection() ? STRING : CONSTRUCTSTRING);
    else error(Code::UNTERMINATED_STRING);
}

void Scanner::forwardSlash() noexcept {
    if(controller.peek('/')) comment();
    else createToken(FORWARDSLASH);
}

void Scanner::comment() noexcept {
    controller.selectEndOfLine();
    controller.formatComment();
    createToken(COMMENT);

    // The comment token includes any newline; comment is a terminator
    controller.consolidateToActive();
    controller.moveToNextChar();
}

void Scanner::createToken(TokenType type) noexcept {
    const Typeset::Selection sel = controller.selection();
    code_model.linkTextToToken(sel);
    code_model.tokens.push_back(Token(sel, type));
}

void Scanner::createIdentifier() {
    controller.formatBasicIdentifier();
    createToken(TokenTypes::IDENTIFIER);
}

void Scanner::scanNumber() noexcept {
    TokenType type = INTEGER;
    controller.selectToNumberEnd();

    code_model.registerCommaSeparatedNumber(controller.selection());

    if(controller.notAtTextEnd() && controller.charRight() == '.'){
        controller.selectNextChar();
        controller.selectToNumberEnd();
        checkForScientificNotationInDecimal();
    }else{
        checkForScientificNotationInInteger();
    }
}

void Scanner::checkForScientificNotationInDecimal() {
    TokenType type = DECIMAL;

    if(controller.notAtTextEnd() && controller.charRight() == 'e'){
        controller.selectNextChar();
        const size_t index = controller.active.index;
        const bool is_negative_exp = (controller.notAtTextEnd() && controller.charRight() == '-');
        if(is_negative_exp) controller.selectNextChar();
        controller.selectToNumberEnd();
        const bool moved = (controller.active.index != index);
        if(!moved){
            controller.active.index = index - 1;
        }else if(is_negative_exp){
            type = DECIMALSCIENTIFIC;
        }
    }

    controller.formatNumber();
    createToken(type);
}

void Scanner::checkForScientificNotationInInteger() {
    TokenType type = INTEGER;

    if(controller.notAtTextEnd() && controller.charRight() == 'e'){
        controller.selectNextChar();
        const size_t index = controller.active.index;
        const bool is_negative_exp = (controller.notAtTextEnd() && controller.charRight() == '-');
        if(is_negative_exp) controller.selectNextChar();
        controller.selectToNumberEnd();
        const bool moved = (controller.active.index != index);
        if(!moved){
            controller.active.index = index - 1;
        }else{
            type = is_negative_exp ? RATIONALSCIENTIFICNODECIMAL : INTEGERSCIENTIFICNODECIMAL;
        }
    }

    controller.formatNumber();
    createToken(type);
}

void Scanner::period() noexcept {
    const size_t index = controller.active.index;
    controller.selectToNumberEnd();
    const bool moved = (controller.active.index != index);

    if(!moved){
        createToken(PERIOD);
    }else{
        checkForScientificNotationInDecimal();
    }
}

void Scanner::scanKeywordOrIdentifier() noexcept {
    controller.selectToIdentifierEnd();

    auto lookup = keywords.find(controller.selectedFlatText());
    if(lookup == keywords.end()){
        createIdentifier();
    }else{
        TokenType type = lookup->second;
        controller.formatKeyword();
        createToken(type);

        //Handle special scanning for file paths here
        if(type == IMPORT){
            scanFilePath();
        }else if(type == FROM){
            scanFilePath();
            controller.skipWhitespace();
            controller.selectToIdentifierEnd();
            if(controller.selection().strView() == "import"){
                controller.formatKeyword();
                createToken(IMPORT);
            }
        }
    }
}

void Scanner::unrecognizedSymbol() noexcept {
    controller.consolidateToAnchor();
    controller.selectNextChar();

    #ifndef NDEBUG
    std::cout << "Scanned unrecognised symbol '" << controller.selectedText() << "'" << std::endl;
    #endif

    error(Code::UNRECOGNIZED_SYMBOL);
}

void Scanner::scanConstruct(TokenType type) noexcept {
    const Typeset::Selection sel = controller.selection();
    code_model.tokens.push_back(Token(sel, type));
    code_model.linkConstructToToken(sel);
    controller.consolidateToAnchor();
    controller.moveToNextChar();
}

void Scanner::close() noexcept {
    controller.consolidateToActive();
    code_model.tokens.push_back(Token(controller.selection(), ARGCLOSE));
}

void Scanner::newline() noexcept {
    Typeset::Marker m = controller.selection().left;
    code_model.tokens.push_back(Token(Typeset::Selection(m, m), NEWLINE));
}

void Scanner::scanFilePath() noexcept {
    controller.skipWhitespace();
    controller.selectToPathEnd();
    if(Module* module = code_model.import(controller.selection())){
        controller.formatSimple(SEM_FILE);
        createToken(FILEPATH);
        code_model.tokens.back().flag = reinterpret_cast<size_t>(module);
    }
}

void Scanner::error(Code::ErrorCode error_code) {
    createToken(SCANNER_ERROR);
    code_model.tokens.back().flag = code_model.errors.size();
    code_model.error(controller.selection(), error_code);
}

}
