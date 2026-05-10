#include "forscape_linker.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

Linker::Linker(const std::vector<ModuleSharedResources*>& module_resources) noexcept
    : module_resources(module_resources), ts(vs), compiler(ast, ts, vs) {

    for(ModuleSharedResources* rsc : module_resources){
        rsc->resolution_status = RS_NotStarted;
        for(Symbol& sym : rsc->symbol_table.symbols) sym.resolution_status = RS_NotStarted;
    }
}

void Linker::link(ModuleSharedResources& entry_point) {
    ast.prepareNary();
    linkModule(entry_point);
    ast.root = ast.finishNary(Code::OP_BLOCK);
}

void Linker::linkModule(ModuleSharedResources& module) {
    if(module.resolution_status != RS_NotStarted) return;
    module.resolution_status = RS_InProgress;

    ModuleSharedResources& previous_module = *m;
    activateModule(module);

    ParseNode root = m->parse_tree.root;
    if(m_ast->getOp(root) == Code::OP_BLOCK){
        const size_t nargs = m_ast->getNumArgs(root);
        for(size_t i = 0; i < nargs; i++) linkGlobalStmt(m_ast->arg(root, i));
    }else{
        linkGlobalStmt(root);
    }

    module.resolution_status = RS_Done;
    activateModule(previous_module);
}

void Linker::activateModule(ModuleSharedResources& module) {
    m = &module;
    m_ast = &module.parse_tree;
    m_ts = &module.ts;
    m_vs = &module.vs;
}

void Linker::linkGlobalStmt(ParseNode pn) {
    switch(m_ast->getOp(pn)){
        case Code::OP_ALGORITHM: linkGlobalAlgorithm(pn); break;
        case Code::OP_EQUAL: linkGlobalAssignment(pn); break;
        default: global_stmt_stack.push_back(clone(pn)); break;
    }

    while(!discovered_prereq.empty()){
        // TODO: resolve rerequisites
    }

    // Add discovered global statements
    for(auto it = global_stmt_stack.crbegin(); it != global_stmt_stack.crend(); it++)
        ast.addNaryChild(*it);
}

void Linker::linkGlobalAlgorithm(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_ALGORITHM);

    // TODO
}

void Linker::linkGlobalAssignment(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_EQUAL);

    ParseNode lhs = m_ast->arg<0>(pn);
    if(m_ast->getOp(lhs) != Code::OP_IDENTIFIER) return;
    SymbolIndex sym_index = m_ast->getSymId(lhs);
    Symbol& sym = m->symbol_table.symbols[sym_index];

    if(sym.resolution_status >= RS_InProgress){
        if(sym.resolution_status == RS_Done) return;

        // Cycle detected
        // TODO: error
        return;
    }

    // TODO: do this

    sym.resolution_status = RS_Done;
}

ParseNode Linker::clone(ParseNode pn) {
    if(pn == NONE) return NONE;

    switch(m_ast->getOp(pn)){
        case Code::OP_IDENTIFIER: return cloneSymbol(pn);
        default: return cloneDefault(pn);
    }
}

ParseNode Linker::cloneDefault(ParseNode pn) {
    ast.prepareNary();
    for(size_t i = 0; i < m_ast->getNumArgs(pn); i++)
        ast.addNaryChild(clone(m_ast->arg(pn, i)));
    ParseNode clone = ast.finishNary(m_ast->getOp(pn), Typeset::Selection(m_ast->getSelection(pn)));
    ast.setFlag(clone, m_ast->getFlag(pn));

    // TODO: type and value

    return clone;
}

ParseNode Linker::cloneSymbol(ParseNode pn) {
    return NONE;
}

}  // namespace Forscape
