#include "forscape_linker.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

GlobalInfo::GlobalInfo(const std::vector<ModuleSharedResources*>& module_resources)
    : module_resources(module_resources) {

    // Initialise local_symbol => global_symbol map
    size_t sym_offset = 0;
    for(ModuleSharedResources* rsc : module_resources){
        module_symbol_offset.push_back(sym_offset);
        if(rsc) sym_offset += rsc->symbols().size();
    }
    symbol_info.resize(sym_offset);
}

void GlobalInfo::addError(const Error& error) {
    errors.push_back(error);
}

Linker::Linker(const std::vector<ModuleSharedResources*>& module_resources) noexcept
    : ts(vs), global_info(module_resources), compiler(ast, ts, vs, global_info) {

    for(ModuleSharedResources* rsc : module_resources){
        rsc->resolution_status = RS_NotStarted;
        for(Symbol* sym : rsc->symbol_table.symbols) sym->resolution_status = RS_NotStarted;
    }
}

void Linker::link(ModuleSharedResources& entry_point) {
    // Clone
    ast.prepareNary();
    linkModule(entry_point);
    ast.root = ast.finishNary(Code::OP_BLOCK, entry_point.parse_tree.getSelection(entry_point.parse_tree.root));

    // Compile
    compiler.compile();

    // Resolve stack/heap offsets
    assignOffsets(ast.root);
}

void Linker::linkModule(ModuleSharedResources& module) {
    if(module.resolution_status != RS_NotStarted) return;
    module.resolution_status = RS_InProgress;

    ModuleSharedResources* previous_module = m;
    activateModule(module);

    ParseNode root = m->parse_tree.root;
    if(m_ast->getOp(root) == Code::OP_BLOCK){
        const size_t nargs = m_ast->getNumArgs(root);
        for(size_t i = 0; i < nargs; i++) linkGlobalStmt(m_ast->arg(root, i));
    }else{
        linkGlobalStmt(root);
    }

    module.resolution_status = RS_Done;
    if(previous_module) activateModule(*previous_module);
}

void Linker::activateModule(ModuleSharedResources& module) {
    m = &module;
    m_ast = &module.parse_tree;
    m_ts = &module.ts;
    m_vs = &module.vs;
}

void Linker::linkGlobalStmt(ParseNode pn) {
    switch(m_ast->getOp(pn)){
        // case Code::OP_ALGORITHM: linkGlobalAlgorithm(pn); break;
        case Code::OP_EQUAL: linkGlobalAssignment(pn); break;
        default: global_stmt_stack.push_back(clone(pn)); break;
    }

    while(!discovered_prereq.empty()){
        // TODO: resolve rerequisites
    }

    // Add discovered global statements
    for(auto it = global_stmt_stack.crbegin(); it != global_stmt_stack.crend(); it++)
        ast.addNaryChildIfNotNone(*it);
    global_stmt_stack.clear();
}

void Linker::linkGlobalAlgorithm(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_ALGORITHM);

    // TODO
}

void Linker::linkGlobalAssignment(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_EQUAL);

    ParseNode lhs = m_ast->arg<0>(pn);
    Symbol* sym = m_ast->getSym(lhs);
    if(sym == nullptr){
        // Still resolve
        global_stmt_stack.push_back(clone(pn));
        return;
    }
    sym = sym->getOriginalSymbol();

    if(sym->resolution_status >= RS_InProgress){
        if(sym->resolution_status == RS_Done) return;

        // Cycle detected
        // TODO: error
        return;
    }

    size_t global_index = global_info.getBucketIndex<true>(sym);
    SymbolGlobalInfo& info = global_info.symbol_info[global_index];

    // Clone types and values, which may have children from different arenas
    info.type = cloneType(*m_ts, sym->type);
    info.value = vs.clone(*m_vs, sym->value);
    ParseNode c = clone(pn);
    ast.setGlobalSymbolIndex(c, global_index);
    global_stmt_stack.push_back(c);

    sym->resolution_status = RS_Done;
}

ParseNode Linker::clone(ParseNode pn) {
    if(pn == NONE) return NONE;

    switch(m_ast->getOp(pn)){
        case Code::OP_IDENTIFIER: return cloneSymbol(pn);
        case Code::OP_SCOPE_ACCESS: return resolveScopeAccess(pn);
        case Code::OP_FROM_IMPORT: resolveFromImport(pn); return NONE;
        case Code::OP_IMPORT: resolveImport(pn); return NONE;
        case Code::OP_VALUE: return cloneValue(pn);

        case Code::OP_DECIMAL_LITERAL:
        case Code::OP_INTEGER_LITERAL:
        case Code::OP_INTEGER_SCIENTIFIC_LITERAL:
        case Code::OP_STRING:
        case Code::OP_RATIONAL_SCIENTIFIC_LITERAL: {
            ParseNode simp = m_ast->getSimplification(pn);
            if(simp != NONE && m_ast->getOp(simp) == Code::OP_VALUE) return cloneValue(simp);
            return cloneDefault(pn);
        }

        default: return cloneDefault(pn);
    }
}

ParseNode Linker::cloneDefault(ParseNode pn) {
    ParseNode simplification = m_ast->getSimplification(pn);
    if(simplification != NONE) pn = simplification;

    ast.prepareNary();
    for(size_t i = 0; i < m_ast->getNumArgs(pn); i++)
        ast.addNaryChild(clone(m_ast->arg(pn, i)));
    ParseNode clone = (m_ast->getOp(pn) == Code::OP_MATRIX)
        ? ast.finishMatrix(m_ast->matrixRows(pn), m_ast->matrixCols(pn), m_ast->getSelection(pn))
        : ast.finishNary(m_ast->getOp(pn), m_ast->getSelection(pn));
    ast.copyFlag(clone, *m_ast, pn);
    ast.setInferredType(clone, cloneType(*m_ts, m_ast->getInferredType(pn)));

    return clone;
}

ParseNode Linker::cloneSymbol(ParseNode pn) {
    if(m_ast->getInferredType(pn) == TypeSystem::MODULE) return NONE;
    Symbol* sym = m_ast->getSym(pn);
    if(sym == nullptr || !m->symbol_table.isLocal(sym)) return NONE;
    Symbol* original_sym = sym->getOriginalSymbol();
    if(original_sym->type == TypeSystem::MODULE) return NONE;
    if(original_sym->module_id >= global_info.module_resources.size()) return NONE;
    ModuleSharedResources* orig_rsc = global_info.module_resources[original_sym->module_id];
    if(!orig_rsc || !orig_rsc->symbol_table.isLocal(original_sym)) return NONE;

    ParseNode clone = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(pn));
    ast.setSym(clone, original_sym);

    size_t global_index = global_info.getBucketIndex<true>(original_sym);
    const SymbolGlobalInfo& info = global_info.symbol_info[global_index];
    ast.setInferredType(clone, info.type);
    setSimplification(clone, info.value);
    ast.setGlobalSymbolIndex(clone, global_index);

    // TODO: for demonstration only, delete this
    m_ast->setInferredType(pn, info.type);
    if(info.value != ValueSystem::UNKNOWN){
        ParseNode p = m_ast->addTerminal(Code::OP_VALUE, Typeset::Selection(m_ast->getSelection(pn)));
        m_ast->setValueIndex(p, m_vs->clone(vs, info.value));
        m_ast->setSimplification(pn, p);
    }

    return clone;
}

ParseNode Linker::cloneValue(ParseNode pn) {
    ParseNode clone = ast.addTerminal(Code::OP_VALUE, m_ast->getSelection(pn));
    ast.setInferredType(clone, cloneType(*m_ts, m_ast->getInferredType(pn)));
    ast.setValueIndex(clone, vs.clone(*m_vs, m_ast->getValueIndex(pn)));

    std::string str;
    vs.writeValue(ast.getValueIndex(clone), str);

    return clone;
}

ParseNode Linker::resolveScopeAccess(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_SCOPE_ACCESS);

    ParseNode lhs = m_ast->lhs(pn);
    if(m_ast->getInferredType(lhs) == TypeSystem::MODULE){
        ParseNode clone = cloneSymbol(m_ast->rhs(pn));
        if(clone == NONE) return NONE;

        // TODO: for demonstration only, delete this
        ParseNode rhs = m_ast->rhs(pn);
        if(Symbol* sym = m_ast->getSym(rhs))
            m_ast->setInferredType(pn, sym->getOriginalSymbol()->type);
        ParseNode simplification = ast.getSimplification(clone);
        if(simplification != NONE){
            ParseNode p = m_ast->addTerminal(Code::OP_VALUE, Typeset::Selection(m_ast->getSelection(pn)));
            m_ast->setValueIndex(p, m_vs->clone(vs, ast.getValueIndex(simplification)));
            m_ast->setSimplification(pn, p);
        }

        return clone;
    }else{
        return cloneDefault(pn);
    }
}

void Linker::setSimplification(ParseNode pn, ValueIndex v) {
    if(v == ValueSystem::UNKNOWN) return;

    ParseNode v_node = ast.addTerminal(Code::OP_VALUE, Typeset::Selection(ast.getSelection(pn)));
    ast.setValueIndex(v_node, v);
    ast.setInferredType(v_node, ast.getInferredType(pn));
    ast.setSimplification(pn, v_node);
}

TypeIndex Linker::cloneType(const TypeSystem& src_ts, TypeIndex src_type) {
    switch(src_ts.getTypeKindIndex(src_type)){
        case TKI_Scalar: return src_type;
        case TKI_String: return TypeSystem::STRING;
        case TKI_Unknown: return TypeSystem::UNKNOWN;
        default: return TypeSystem::UNKNOWN;
    }
}

void Linker::resolveImport(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_IMPORT || m_ast->getOp(pn) == Code::OP_FROM_IMPORT);

    ParseNode file_ref = m_ast->arg<0>(pn);
    if(file_ref == NONE || m_ast->getOp(file_ref) != Code::OP_FILE_REF) return;
    const size_t module_index = m_ast->getModuleId(file_ref);
    if(module_index >= global_info.module_resources.size()) return;

    ModuleSharedResources* imported = global_info.module_resources[module_index];
    if(imported == nullptr) return;
    linkModule(*imported);
}

void Linker::resolveFromImport(ParseNode pn) {
    resolveImport(pn);

    const size_t nargs = m_ast->getNumArgs(pn);
    for(size_t i = 1; i < nargs; i+=2){
        ParseNode orig = m_ast->arg(pn, i);
        Symbol* sym = m_ast->getSym(orig);
        if(!sym) continue;
        sym = sym->getOriginalSymbol();
        size_t global_index = global_info.getBucketIndex(sym);
        const SymbolGlobalInfo& info = global_info.symbol_info[global_index];

        // TODO: for demonstration only, delete this
        // But how do you annotate the old parse tree, particularly for no-ops like this?
        m_ast->setInferredType(orig, info.type);
        if(info.value != ValueSystem::UNKNOWN){
            ParseNode p = m_ast->addTerminal(Code::OP_VALUE, Typeset::Selection(m_ast->getSelection(pn)));
            m_ast->setValueIndex(p, m_vs->clone(vs, info.value));
            m_ast->setSimplification(orig, p);

            ParseNode alias = m_ast->arg(pn, i+1);
            if(alias != NONE){
                m_ast->setInferredType(alias, info.type);
                m_ast->setSimplification(alias, p);
            }
        }
    }
}

void Linker::assignOffsets(ParseNode pn) noexcept {
    if(pn == NONE) return;

    switch(ast.getOp(pn)){
        case Code::OP_EQUAL:
        case Code::OP_LET:{
            ParseNode lhs = ast.arg<0>(pn);
            if(lhs != NONE && ast.getOp(lhs) == Code::OP_IDENTIFIER){
                const size_t idx = ast.getGlobalSymbolIndex(lhs);
                if(idx < global_info.symbol_info.size())
                    global_info.symbol_info[idx].stack_index = stack_size++;
            }
            if(ast.getNumArgs(pn) > 1) assignOffsets(ast.arg<1>(pn));
            break;
        }

        case Code::OP_IDENTIFIER:{
            const size_t idx = ast.getGlobalSymbolIndex(pn);
            if(idx < global_info.symbol_info.size() && global_info.symbol_info[idx].stack_index != NONE)
                ast.setNumArgs(pn, stack_size - global_info.symbol_info[idx].stack_index);
            break;
        }

        default: for(size_t i = 0; i < ast.getNumArgs(pn); i++) assignOffsets(ast.arg(pn, i));
    }
}

template<bool known_local> size_t GlobalInfo::getBucketIndex(Symbol* sym) const noexcept {
    if(known_local) assert(sym->getOriginalSymbol() == sym);
    else sym = sym->getOriginalSymbol();

    const size_t module_id = sym->module_id;
    const size_t local_index = module_resources[module_id]->symbol_table.getIndex(sym);
    const size_t offset = module_symbol_offset[module_id];
    const size_t global_index = offset + local_index;

    return global_index;
}

}  // namespace Forscape
