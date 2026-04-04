#ifndef FORSCAPE_COMPILER_H
#define FORSCAPE_COMPILER_H

#include "forscape_common.h"

namespace Forscape {

class AbstractSyntaxTree;
class TypeSystem;

class Compiler {
private:
    ModuleSharedResources& rsc;
    AbstractSyntaxTree& ast;
    TypeSystem& ts;

public:
    Compiler(ModuleSharedResources& rsc) noexcept;
    void compile();
    void queueNode(AstNodeIndex node_index);

private:
    std::vector<AstNodeIndex> worklist;

    void inferType(AstNodeIndex node_index);
    void inferTypeAdd(AstNodeIndex node_index);
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_COMPILER_H
