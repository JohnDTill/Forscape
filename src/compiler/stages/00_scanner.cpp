#include "00_scanner.h"

#include "../forscape_code_model.h"

#include "../code_items/forscape_code_item_identifier.h"

namespace Forscape {

Module::Scanner::Scanner(CodeModel& code_model) noexcept
    : code_model(code_model), controller(&code_model.source_file_document) {
    controller.moveToStartOfDocument();
}

void Module::Scanner::scanAll() noexcept {
    assert(controller.atStart());
    while(!controller.atEnd()) scanToken();
    controller.moveToStartOfDocument();
}

void Module::Scanner::scanToken() noexcept {
    controller.skipWhitespace();

    //EVENTUALLY: look at symbol perfect hashing
    switch (controller.scan()) {
        // FORSCAPE_SCANNER_CASES  // TODO: big autogen

        case '_': scanKeywordOrIdentifier(); break;

        // case SCANNER_NUMBER_END_CONSTRUCT: close(); break;
        // case '\n': newline(); break;
        case '\0': break;

        default: break;
        //    unrecognizedSymbol(code);
    }
}

//void Module::Scanner::scanString() noexcept {
//    if(controller.selectToStringEnd()){
//        createToken(STRING);
//    }else{
//        error(UNTERMINATED_STRING);
//    }
//}

//void Module::Scanner::forwardSlash() noexcept {
//    if(controller.peek('/')) comment();
//    else createToken(FORWARDSLASH);
//}

//void Module::Scanner::comment() noexcept {
//    controller.selectEndOfLine();
//    controller.anchor.index += 2;

//    createToken(COMMENT);
//}

void Module::Scanner::scanNumber() noexcept {
    controller.selectToNumberEnd();
    code_model.createBasicCodeElement(controller.selection(), CODE_ITEM_TYPE_INTEGER);
}

void Module::Scanner::scanKeywordOrIdentifier() noexcept {
    controller.selectToIdentifierEnd();

    //auto lookup = keywords.find(controller.selectedFlatText());
    //if(lookup == keywords.end()){
        code_model.createCodeElement<Identifier>(controller.selection());
    //}else{
    //    CodeItemType type = lookup->second;
    //    createToken(type);

        //Handle special scanning for file paths here
//        if(type == IMPORT){
//            scanFilePath();
//        }else if(type == FROM){
//            scanFilePath();
//            controller.skipWhitespace();
//            controller.selectToIdentifierEnd();
//            if(controller.selection().strView() == "import"){
//                createToken(IMPORT);
//            }
//        }
    //}
}

//void Module::Scanner::unrecognizedSymbol(uint32_t code) noexcept {
//    if(isZeroWidth(code)){
//        controller.anchor.decrementCodepoint();
//    }

//    error(UNRECOGNIZED_SYMBOL);
//}

//void Module::Scanner::scanConstruct(CodeItemType type) noexcept {
//    createToken(type);
//    controller->consolidateToAnchor();
//    controller->moveToNextChar();
//}

//void Module::Scanner::close() noexcept {
//    createToken(ARGCLOSE);
//    controller.consolidateToActive();
//}

//void Module::Scanner::error(ErrorCode code) noexcept {
//    createToken(SCANNER_ERROR);
//    // DO THIS: give error feedback
//}

//void Module::Scanner::newline() noexcept {
//    createToken(NEWLINE);
//}

//void Module::Scanner::scanFilePath() noexcept {
//    //EVENTUALLY: what are the pros & cons of requiring fully hardcoded import paths?
//    //e.g. would there be advantages to the import path being calculated by a compile-time expression?

//    controller->skipWhitespace();
//    controller->selectToPathEnd();

//    if(!controller->hasSelection()){
//        // DO THIS: give error feedback
//    }else{
//        createToken(FILEPATH);
//    }
//}

// DO THIS

}
