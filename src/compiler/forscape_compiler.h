#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "forscape_common.h"

namespace Forscape {

class AbstractSyntaxTree;

class Compiler {
private:
    ModuleSharedResources& rsc;
    AbstractSyntaxTree& ast;

public:
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile();

private:

};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
