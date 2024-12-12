#ifndef FORSCAPE_SCANNER_H
#define FORSCAPE_SCANNER_H

#include "typeset_controller.h"

#include "forscape_code_item.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

class Scanner {
private:
    CodeModel& code_model;
    Typeset::Controller controller;

    // EVENTUALLY: look at keyword perfect hashing
    static FORSCAPE_STATIC_MAP<std::string_view, CodeItemType> keywords;

public:
    Scanner(CodeModel& code_model) noexcept;
    void scan() alloc_except;

private:
    void scanToken() alloc_except;
    void scanString() alloc_except;
    void forwardSlash() alloc_except;
    void comment() alloc_except;
    void createToken(CodeItemType type) alloc_except;
    void createNaryToken(CodeItemType type) alloc_except;
    void scanNumber() alloc_except;
    void scanKeywordOrIdentifier() alloc_except;
    void unrecognizedSymbol() alloc_except;
    void scanConstruct(CodeItemType type) alloc_except;
    void close() alloc_except;
    void newline() alloc_except;
    void scanFilePath() alloc_except;
};

}

#endif  // FORSCAPE_SCANNER_H
