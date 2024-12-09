#ifndef FORSCAPE_SCANNER_H
#define FORSCAPE_SCANNER_H

#include "forscape_code_model.h"
#include "typeset_controller.h"

#include "forscape_code_item.h"

namespace Forscape {

class Module::Scanner {
private:
    CodeModel& code_model;
    Typeset::Controller controller;
    // static FORSCAPE_STATIC_MAP<std::string_view, CodeItemType> keywords; //EVENTUALLY: look at keyword perfect hashing

public:
    Scanner(CodeModel& code_model) noexcept;
    void scanAll() alloc_except;
    void scanToken() alloc_except;

private:
    // void scanString() alloc_except;
    // void forwardSlash() alloc_except;
    //void comment() alloc_except;
    void createToken(CodeItemType type) alloc_except;
    void scanNumber() alloc_except;
    void scanKeywordOrIdentifier() alloc_except;
    // void unrecognizedSymbol(uint32_t code) alloc_except;
    // void scanConstruct(CodeItemType type) alloc_except;
    // void close() alloc_except;
    // void error(ErrorCode code) alloc_except;
    // void newline() alloc_except;
    // void endOfFile() alloc_except;
    // void scanFilePath() alloc_except;

    // DO THIS
    //    Create tokens from source file
    //    Create code model from source file
    //    Map source document to code model
    //    Identify files in project
};

}

#endif  // FORSCAPE_SCANNER_H
