#include "forscape_compiler.h"

#include "forscape_thread_shared_resources.h"
#include "forscape_typesystem.h"

#include "forscape_module.h"

namespace Forscape {

Compiler::Compiler(ModuleSharedResources& rsc) noexcept
    : rsc(rsc), ast(rsc.parse_tree), ts(rsc.ts) {}

void Compiler::compile() {
    compileStmt(ast.root);
}

void Compiler::error(const Typeset::Selection& selection, const std::string& msg) {
    rsc.addThreadsafeError(Error(selection, msg));
}

void Compiler::compileStmt(ParseNode pn) {
    switch (ast.getOp(pn)) {
        default: error(ast.getSelection(pn), "Type Error: stmt not implemented");
            // TODO: this should use lifted source for selection
    }
}

}  // namespace Forscape
