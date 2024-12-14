#ifndef FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H
#define FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H

namespace Forscape {

class Module;
typedef Module CodeModel;

class SymbolLexicalResolver {
private:
    CodeModel& code_model;

public:
    SymbolLexicalResolver(CodeModel& code_model) noexcept;
    void resolve();
};

}

#endif  // FORSCAPE_SYMBOL_LEXICAL_RESOLVER_H
