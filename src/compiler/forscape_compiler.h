#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "forscape_common.h"

namespace Forscape {

class TypeSystem;

class Compiler {
private:
    ModuleSharedResources& rsc;
    Code::ParseTree& ast;
    TypeSystem& ts;

public:
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile();

private:
    void error(const Typeset::Selection& selection, const std::string& msg);

    void compileStmt(ParseNode pn);
    void compileBlockStmt(ParseNode pn);

};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
