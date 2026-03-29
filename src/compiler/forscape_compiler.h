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
    void queueNode(AstNodeIndex node_index);

    std::vector<AstNodeIndex> worklist;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
