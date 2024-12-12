#include "00_scanner.h"

#include "../forscape_code_model.h"

#include "../code_items/forscape_code_item_identifier.h"
#include "construct_codes.h"
#include "forscape_unicode.h"

namespace Forscape {

FORSCAPE_STATIC_MAP<std::string_view, CodeItemType> Scanner::keywords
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
    if(controller.selectToStringEnd()) createToken(CODE_ITEM_TYPE_STRING);
    else code_model.createQuotedError(controller.selection(), UnterminatedString);
}

void Scanner::forwardSlash() noexcept {
    if(controller.peek('/')) comment();
    else createToken(CODE_ITEM_TYPE_FORWARDSLASH);
}

void Scanner::comment() noexcept {
    controller.selectEndOfLine();
    createToken(CODE_ITEM_TYPE_COMMENT);

    // The comment token includes any newline; comment is a terminator
    controller.consolidateToActive();
    controller.moveToNextChar();
}

void Scanner::createToken(CodeItemType type) noexcept {
    code_model.createBasicCodeElement(controller.selection(), type);
}

void Scanner::createNaryToken(CodeItemType type) alloc_except {
    code_model.createCodeElement<CodeItemNary>(controller.selection(), type);
}

void Scanner::scanNumber() noexcept {
    controller.selectToNumberEnd();
    code_model.createBasicCodeElement(controller.selection(), CODE_ITEM_TYPE_INTEGER);
}

void Scanner::scanKeywordOrIdentifier() noexcept {
    controller.selectToIdentifierEnd();

    auto lookup = keywords.find(controller.selectedFlatText());
    if(lookup == keywords.end()){
        code_model.createCodeElement<Identifier>(controller.selection());
    }else{
        CodeItemType type = lookup->second;
        createToken(type);

        //Handle special scanning for file paths here
        if(type == CODE_ITEM_TYPE_IMPORT){
            scanFilePath();
        }else if(type == CODE_ITEM_TYPE_FROM){
            scanFilePath();
            controller.skipWhitespace();
            controller.selectToIdentifierEnd();
            if(controller.selection().strView() == "import")
                createToken(CODE_ITEM_TYPE_IMPORT);
        }
    }
}

void Scanner::unrecognizedSymbol() noexcept {
    controller.consolidateToAnchor();
    controller.selectNextChar();
    code_model.createQuotedError(controller.selection(), UnrecognisedCharacter);
}

void Scanner::scanConstruct(CodeItemType type) noexcept {
    code_model.createConstructCodeElement(controller.selection(), type);
    controller.consolidateToAnchor();
    controller.moveToNextChar();
}

void Scanner::close() noexcept {
    code_model.createSelectionlessCodeElement(CODE_ITEM_TYPE_ARGCLOSE);
    controller.consolidateToActive();
}

void Scanner::newline() noexcept {
    createToken(CODE_ITEM_TYPE_NEWLINE);
}

void Scanner::scanFilePath() noexcept {
    controller.skipWhitespace();
    controller.selectToPathEnd();
    code_model.import(controller.selection());
}

}
