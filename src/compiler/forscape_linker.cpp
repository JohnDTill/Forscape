#include "forscape_linker.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

Linker::Linker(
        Code::ParseTree& ast,
        TypeSystem& ts,
        ValueSystem& vs,
        const std::vector<ModuleSharedResources*>& module_resources) noexcept
    : ast(ast), vs(vs), ts(ts), module_resources(module_resources) {
    for(ModuleSharedResources* rsc : module_resources){
        if(!rsc) continue;
        for(Symbol* sym : rsc->symbol_table.symbols) sym->resolution_status = RS_NotStarted;
    }
}

void Linker::link(ModuleSharedResources& entry_point) {
    // Lower already-compiled module ASTs into a single flat executable AST
    ast.prepareNary();
    linkModule(entry_point);
    ast.root = ast.finishNary(Code::OP_BLOCK, entry_point.parse_tree.getSelection(entry_point.parse_tree.root));

    // Resolve VM stack offsets keyed by Symbol*
    assignOffsets(ast.root);
}

void Linker::linkModule(ModuleSharedResources& module) {
    if(!linked_modules.insert(&module).second) return;

    ModuleSharedResources* previous_module = m;
    activateModule(module);

    ParseNode root = m->parse_tree.root;
    if(m_ast->getOp(root) == Code::OP_BLOCK){
        const size_t nargs = m_ast->getNumArgs(root);
        for(size_t i = 0; i < nargs; i++) linkGlobalStmt(m_ast->arg(root, i));
    }else{
        linkGlobalStmt(root);
    }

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
        case Code::OP_EQUAL: linkGlobalAssignment(pn); break;
        default: global_stmt_stack.push_back(clone(pn)); break;
    }

    for(auto it = global_stmt_stack.crbegin(); it != global_stmt_stack.crend(); it++)
        ast.addNaryChildIfNotNone(*it);
    global_stmt_stack.clear();
}

void Linker::linkGlobalAssignment(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_EQUAL);

    ParseNode lhs = m_ast->arg<0>(pn);
    Symbol* sym = m_ast->getSym(lhs);
    if(sym == nullptr){
        global_stmt_stack.push_back(clone(pn));
        return;
    }
    sym = sym->getOriginalSymbol();

    if(sym->resolution_status >= RS_InProgress) return;
    sym->resolution_status = RS_InProgress;

    ParseNode c = clone(pn);
    global_stmt_stack.push_back(c);

    sym->resolution_status = RS_Done;
}

ParseNode Linker::clone(ParseNode pn) {
    if(pn == nullptr) return nullptr;

    switch(m_ast->getOp(pn)){
        case Code::OP_ALGORITHM: return cloneAlgorithm(pn);
        case Code::OP_IDENTIFIER: return cloneSymbol(pn);
        case Code::OP_SCOPE_ACCESS: return resolveScopeAccess(pn);
        case Code::OP_FROM_IMPORT: resolveFromImport(pn); return nullptr;
        case Code::OP_IMPORT: resolveImport(pn); return nullptr;
        case Code::OP_SYM: return nullptr;
        case Code::OP_VALUE: return cloneValue(pn);

        case Code::OP_DECIMAL_LITERAL:
        case Code::OP_INTEGER_LITERAL:
        case Code::OP_INTEGER_SCIENTIFIC_LITERAL:
        case Code::OP_STRING:
        case Code::OP_RATIONAL_SCIENTIFIC_LITERAL: {
            ParseNode simp = m_ast->getSimplification(pn);
            if(simp != nullptr && m_ast->getOp(simp) == Code::OP_VALUE) return cloneValue(simp);
            return cloneDefault(pn);
        }

        default: return cloneDefault(pn);
    }
}

ParseNode Linker::cloneAlgorithm(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_ALGORITHM);
    ParseNode cloned = cloneDefault(pn);
    ParseNode name = ast.algName(cloned);
    if(name != nullptr && ast.getOp(name) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(name))
            cloned_algs[sym] = cloned;
    }
    return cloned;
}

ParseNode Linker::cloneDefault(ParseNode pn) {
    const Code::Op op = m_ast->getOp(pn);
    ParseNode simplification = m_ast->getSimplification(pn);
    if(simplification != nullptr && simplification != pn && op != Code::OP_LET && op != Code::OP_EQUAL){
        if(m_ast->getOp(simplification) == Code::OP_VALUE) return cloneValue(simplification);
        if(op == Code::OP_ADDITION || op == Code::OP_SUBTRACTION || op == Code::OP_UNARY_MINUS ||
           op == Code::OP_MULTIPLICATION || op == Code::OP_IMPLICIT_MULTIPLY || op == Code::OP_CROSS ||
           op == Code::OP_DIVIDE || op == Code::OP_FORWARDSLASH || op == Code::OP_FRACTION ||
           op == Code::OP_EQUAL_TO || op == Code::OP_NOT_EQUAL || op == Code::OP_LESS || op == Code::OP_GREATER ||
           op == Code::OP_LOGICAL_NOT || op == Code::OP_LOGICAL_AND || op == Code::OP_LOGICAL_OR ||
           op == Code::OP_GROUP_PAREN || op == Code::OP_GROUP_BRACKET)
            return clone(simplification);
    }

    ast.prepareNary();
    for(size_t i = 0; i < m_ast->getNumArgs(pn); i++)
        ast.addNaryChild(clone(m_ast->arg(pn, i)));
    ParseNode cloned = (m_ast->getOp(pn) == Code::OP_MATRIX)
        ? ast.finishMatrix(m_ast->matrixRows(pn), m_ast->matrixCols(pn), m_ast->getSelection(pn))
        : ast.finishNary(m_ast->getOp(pn), m_ast->getSelection(pn));
    ast.copyFlag(cloned, *m_ast, pn);
    ast.setInferredType(cloned, cloneType(*m_ts, m_ast->getInferredType(pn)));

    return cloned;
}

ParseNode Linker::cloneSymbol(ParseNode pn) {
    if(m_ast->getInferredType(pn) == TypeSystem::MODULE) return nullptr;
    Symbol* sym = m_ast->getSym(pn);
    if(sym == nullptr || !m->symbol_table.isLocal(sym)) return nullptr;
    Symbol* original_sym = sym->getOriginalSymbol();
    if(original_sym->type == TypeSystem::MODULE) return nullptr;
    if(original_sym->module_id >= module_resources.size()) return nullptr;
    ModuleSharedResources* orig_rsc = module_resources[original_sym->module_id];
    if(!orig_rsc || !orig_rsc->symbol_table.isLocal(original_sym)) return nullptr;

    ParseNode cloned = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(pn));
    ast.setSym(cloned, original_sym);
    ast.setInferredType(cloned, cloneType(orig_rsc->ts, original_sym->type));
    if(original_sym->value != ValueSystem::UNKNOWN)
        setSimplification(cloned, vs.clone(orig_rsc->vs, original_sym->value));

    return cloned;
}

ParseNode Linker::cloneValue(ParseNode pn) {
    ParseNode cloned = ast.addTerminal(Code::OP_VALUE, m_ast->getSelection(pn));
    ast.setInferredType(cloned, cloneType(*m_ts, m_ast->getInferredType(pn)));
    ast.setValueIndex(cloned, vs.clone(*m_vs, m_ast->getValueIndex(pn)));

    return cloned;
}

ParseNode Linker::resolveScopeAccess(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_SCOPE_ACCESS);

    ParseNode lhs = m_ast->lhs(pn);
    if(m_ast->getInferredType(lhs) == TypeSystem::MODULE){
        return cloneSymbol(m_ast->rhs(pn));
    }else{
        return cloneDefault(pn);
    }
}

void Linker::setSimplification(ParseNode pn, ValueIndex v) {
    if(v == ValueSystem::UNKNOWN) return;

    ParseNode v_node = ast.addTerminal(Code::OP_VALUE, ast.getSelection(pn));
    ast.setValueIndex(v_node, v);
    ast.setInferredType(v_node, ast.getInferredType(pn));
    ast.setSimplification(pn, v_node);
}

TypeIndex Linker::cloneType(const TypeSystem& src_ts, TypeIndex src_type) {
    switch(src_ts.getTypeKindIndex(src_type)){
        case TKI_Scalar: return src_type;
        case TKI_Bool: return TypeSystem::BOOLEAN;
        case TKI_SymBool: return TypeSystem::SYMBOLIC_BOOL;
        case TKI_String: return TypeSystem::STRING;
        case TKI_Void: return TypeSystem::VOID;
        case TKI_Unknown: return TypeSystem::UNKNOWN;
        default: return TypeSystem::UNKNOWN;
    }
}

void Linker::resolveImport(ParseNode pn) {
    assert(m_ast->getOp(pn) == Code::OP_IMPORT || m_ast->getOp(pn) == Code::OP_FROM_IMPORT);

    ParseNode file_ref = m_ast->arg<0>(pn);
    if(file_ref == nullptr || m_ast->getOp(file_ref) != Code::OP_FILE_REF) return;
    const size_t module_index = m_ast->getModuleId(file_ref);
    if(module_index >= module_resources.size()) return;

    ModuleSharedResources* imported = module_resources[module_index];
    if(imported == nullptr) return;
    linkModule(*imported);
}

void Linker::resolveFromImport(ParseNode pn) {
    resolveImport(pn);
}

size_t Linker::allocSlot(const Symbol* sym) noexcept {
    const size_t raw = activeStackSize()++;
    const size_t encoded = (function_depth > 0) ? (Code::ParseTree::LOCAL_SLOT_BIT | raw) : raw;
    stack_slots[sym] = encoded;
    return encoded;
}

void Linker::assignOffsets(ParseNode pn) noexcept {
    if(pn == nullptr) return;

    switch(ast.getOp(pn)){
        case Code::OP_ALGORITHM: assignAlgorithmOffsets(pn); break;
        case Code::OP_CALL: assignCallOffsets(pn); break;
        case Code::OP_EQUAL:{
            ParseNode lhs = ast.arg<0>(pn);
            if(lhs != nullptr && ast.getOp(lhs) == Code::OP_IDENTIFIER){
                if(const Symbol* sym = ast.getSym(lhs))
                    allocSlot(sym);
            }
            if(ast.getNumArgs(pn) > 1) assignOffsets(ast.arg<1>(pn));
            break;
        }

        case Code::OP_LET:{
            if(ast.getNumArgs(pn) > 2) assignOffsets(ast.arg<2>(pn));
            ParseNode lhs = ast.arg<0>(pn);
            if(lhs != nullptr && ast.getOp(lhs) == Code::OP_IDENTIFIER){
                if(const Symbol* sym = ast.getSym(lhs))
                    allocSlot(sym);
            }
            break;
        }

        case Code::OP_FOR:{
            const size_t outer_stack = activeStackSize();
            assignOffsets(ast.arg<0>(pn));
            assignOffsets(ast.arg<1>(pn));
            assignOffsets(ast.arg<2>(pn));
            const size_t body_stack = activeStackSize();
            assignOffsets(ast.arg<3>(pn));
            activeStackSize() = body_stack;
            activeStackSize() = outer_stack;
            break;
        }

        case Code::OP_IF:{
            assignOffsets(ast.arg<0>(pn));
            const size_t saved_stack_size = activeStackSize();
            assignOffsets(ast.arg<1>(pn));
            activeStackSize() = saved_stack_size;
            break;
        }

        case Code::OP_IF_ELSE:{
            assignOffsets(ast.arg<0>(pn));
            const size_t saved_stack_size = activeStackSize();
            assignOffsets(ast.arg<1>(pn));
            activeStackSize() = saved_stack_size;
            assignOffsets(ast.arg<2>(pn));
            activeStackSize() = saved_stack_size;
            break;
        }

        case Code::OP_LEXICAL_SCOPE:{
            const size_t saved_stack_size = activeStackSize();
            for(size_t i = 0; i < ast.getNumArgs(pn); i++) assignOffsets(ast.arg(pn, i));
            activeStackSize() = saved_stack_size;
            break;
        }

        case Code::OP_PRODUCT: assignBigOpOffsets(pn); break;
        case Code::OP_SUMMATION: assignBigOpOffsets(pn); break;

        case Code::OP_SWITCH:{
            assignOffsets(ast.arg<0>(pn));
            for(size_t i = 1; i < ast.getNumArgs(pn); i++){
                ParseNode clause = ast.arg(pn, i);
                if(clause == nullptr) continue;
                if(ast.getOp(clause) == Code::OP_CASE) assignOffsets(ast.lhs(clause));
                const size_t saved_stack_size = activeStackSize();
                assignOffsets(ast.rhs(clause));
                activeStackSize() = saved_stack_size;
            }
            break;
        }

        case Code::OP_WHILE:{
            assignOffsets(ast.arg<0>(pn));
            const size_t saved_stack_size = activeStackSize();
            assignOffsets(ast.arg<1>(pn));
            activeStackSize() = saved_stack_size;
            break;
        }

        case Code::OP_IDENTIFIER:{
            if(const Symbol* sym = ast.getSym(pn)){
                auto it = stack_slots.find(sym);
                if(it != stack_slots.end())
                    ast.setNumArgs(pn, it->second);
            }
            break;
        }

        default: for(size_t i = 0; i < ast.getNumArgs(pn); i++) assignOffsets(ast.arg(pn, i));
    }
}

void Linker::assignAlgorithmOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_ALGORITHM);
    ParseNode params = ast.paramList(pn);
    const size_t nparams = (params != nullptr) ? ast.getNumArgs(params) : 0;

    // Default parameter expressions are evaluated in the enclosing scope
    for(size_t i = 0; i < nparams; i++){
        ParseNode param = ast.arg(params, i);
        if(param != nullptr && ast.getOp(param) == Code::OP_EQUAL)
            assignOffsets(ast.rhs(param));
    }

    const size_t saved_local_size = local_stack_size;
    local_stack_size = 0;
    function_depth++;

    for(size_t i = 0; i < nparams; i++){
        ParseNode param = ast.arg(params, i);
        if(param == nullptr) continue;
        if(ast.getOp(param) == Code::OP_EQUAL) param = ast.lhs(param);
        if(param != nullptr && ast.getOp(param) == Code::OP_IN) param = ast.lhs(param);
        if(param != nullptr && ast.getOp(param) == Code::OP_IDENTIFIER){
            if(const Symbol* sym = ast.getSym(param)){
                const size_t slot = allocSlot(sym);
                ast.setNumArgs(param, slot);
            }
        }
    }

    assignOffsets(ast.body(pn));

    function_depth--;
    local_stack_size = saved_local_size;
}

void Linker::assignCallOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_CALL);
    ParseNode called = ast.arg<0>(pn);
    if(called != nullptr && ast.getOp(called) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(called)){
            auto it = cloned_algs.find(sym);
            if(it != cloned_algs.end()){
                ast.setNodeRef(called, it->second);
            }else{
                assignOffsets(called);
            }
        }
    }else{
        assignOffsets(called);
    }

    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 1; i < nargs; i++){
        ParseNode arg = ast.arg(pn, i);
        if(arg != nullptr && ast.getOp(arg) == Code::OP_EQUAL){
            assignOffsets(ast.rhs(arg));
        }else{
            assignOffsets(arg);
        }
    }
}

void Linker::assignBigOpOffsets(ParseNode pn) noexcept {
    ParseNode assign = ast.arg<0>(pn);
    if(assign == nullptr || ast.getOp(assign) != Code::OP_ASSIGN) return;
    assignOffsets(ast.rhs(assign));
    assignOffsets(ast.arg<1>(pn));

    const size_t saved_stack_size = activeStackSize();
    ParseNode id = ast.lhs(assign);
    if(id != nullptr && ast.getOp(id) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(id)){
            const size_t slot = allocSlot(sym);
            ast.setNumArgs(id, slot);
        }
    }
    assignOffsets(ast.arg<2>(pn));
    activeStackSize() = saved_stack_size;
}

}  // namespace Forscape
