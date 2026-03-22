#include "forscape_compiler.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

Compiler::Compiler(ModuleSharedResources& rsc) noexcept
    : rsc(rsc), ast(rsc.ast) {}

void Compiler::compile() {
    // TODO
}

}  // namespace Forscape
