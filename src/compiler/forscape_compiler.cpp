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
        case Code::OP_BLOCK: compileBlockStmt(pn); break;
        default: error(ast.getSelection(pn), "type checking not implemented for this stmt");
            // TODO: this should use lifted source for selection
    }
}

void Compiler::compileBlockStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_BLOCK);
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++) compileStmt(ast.arg(pn, i));
}

}  // namespace Forscape
