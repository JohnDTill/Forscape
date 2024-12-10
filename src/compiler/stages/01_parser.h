#ifndef FORSCAPE_PARSER_H
#define FORSCAPE_PARSER_H

#include "forscape_code_item.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

class Parser {
private:
    CodeModel& code_model;

public:
    Parser(CodeModel& code_model) noexcept;
    void parse();
};

}

#endif  // FORSCAPE_SCANNER_H
