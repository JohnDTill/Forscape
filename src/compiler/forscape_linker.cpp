#include "forscape_linker.h"

#include "forscape_thread_shared_resources.h"

namespace Forscape {

Linker::Linker(
        Code::ParseTree& ast,
        TypeSystem& ts,
        ValueSystem& vs,
        const std::vector<ModuleSharedResources*>& module_resources) noexcept
    : ast(ast), vs(vs), ts(ts), module_resources(module_resources),
      module_symbol_offsets(module_resources.size(), 0),
      linked_modules(module_resources.size(), 0) {
    size_t total_symbols = 0;
    for(size_t i = 0; i < module_resources.size(); ++i){
        module_symbol_offsets[i] = total_symbols;
        if(module_resources[i]) total_symbols += module_resources[i]->symbol_table.symbols.size();
    }
    symbol_info.resize(total_symbols);
}

size_t Linker::globalSymbolId(const Symbol* sym) const noexcept {
    assert(sym != nullptr);
    assert(sym->module_id < module_symbol_offsets.size());
    assert(module_resources[sym->module_id] != nullptr);
    assert(sym->local_index < module_resources[sym->module_id]->symbol_table.symbols.size());
    return module_symbol_offsets[sym->module_id] + sym->local_index;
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
    assert(module.module_id < linked_modules.size());
    if(linked_modules[module.module_id]) return;
    linked_modules[module.module_id] = 1;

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

    auto& info = symbol_info[globalSymbolId(sym)];
    if(info.linked) return;
    info.linked = true;

    ParseNode c = clone(pn);
    global_stmt_stack.push_back(c);
}

ParseNode Linker::clone(ParseNode pn) {
    if(pn == nullptr) return nullptr;

    switch(m_ast->getOp(pn)){
        case Code::OP_ALGORITHM: return cloneAlgorithm(pn);
        case Code::OP_AMBIGUOUS_PARENTHETICAL: return clone(m_ast->getNodeRef(pn));
        case Code::OP_CALL: {
            if(m_ast->getNumArgs(pn) == 2){
                const TypeIndex called_t = m_ast->getInferredType(m_ast->arg<0>(pn));
                const TypeKindIndex called_k = m_ts->getTypeKindIndex(called_t);
                if(called_k == TKI_Scalar || m_ts->isMatrix(called_t)){
                    ParseNode simp = m_ast->getSimplification(pn);
                    if(simp != nullptr && m_ast->getOp(simp) == Code::OP_VALUE) return cloneValue(simp);
                    ParseNode c0 = clone(m_ast->arg<0>(pn));
                    ParseNode c1 = clone(m_ast->arg<1>(pn));
                    ParseNode mult = ast.addNode<2>(Code::OP_IMPLICIT_MULTIPLY, m_ast->getSelection(pn), {c0, c1});
                    ast.setInferredType(mult, cloneType(*m_ts, *m_vs, m_ast->getInferredType(pn)));
                    ast.setRationalConversionOption(mult, m->settings.getRationalConversionOption());
                    return mult;
                }
            }
            return cloneDefault(pn);
        }
        case Code::OP_IDENTIFIER: return cloneSymbol(pn);
        case Code::OP_LAMBDA: return cloneAlgorithm(pn);
        case Code::OP_SCOPE_ACCESS: return resolveScopeAccess(pn);
        case Code::OP_SINGLE_CHAR_MULT_PROXY: return clone(m_ast->getNodeRef(pn));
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
    const Code::Op op = m_ast->getOp(pn);
    assert(op == Code::OP_ALGORITHM || op == Code::OP_LAMBDA);

    // Materialize value captures as OP_LIST of OP_EQUAL(inner_id, outer_id)
    ParseNode src_val_cap = m_ast->valCapList(pn);
    ParseNode cloned_val_cap = nullptr;
    if(src_val_cap != nullptr && m_ast->valListSize(src_val_cap) > 0){
        const size_t nval = m_ast->valListSize(src_val_cap);
        ast.prepareNary();
        for(size_t i = 0; i < nval; i++){
            ParseNode src_arg = m_ast->arg(src_val_cap, i);
            if(src_arg == nullptr || m_ast->getOp(src_arg) != Code::OP_IDENTIFIER) continue;
            Symbol* inner_sym = m_ast->getSym(src_arg);
            if(inner_sym == nullptr) continue;
            const Symbol* outer_sym = inner_sym->shadowedVar();
            if(outer_sym == nullptr) continue;
            Symbol* inner_orig = inner_sym->getOriginalSymbol();
            Symbol* outer_orig = const_cast<Symbol*>(outer_sym->getOriginalSymbol());

            ParseNode inner_id = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(src_arg));
            ast.setSym(inner_id, inner_orig);
            ParseNode outer_id = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(src_arg));
            ast.setSym(outer_id, outer_orig);
            ast.addNaryChild(ast.addNode<2>(Code::OP_EQUAL, m_ast->getSelection(src_arg), {inner_id, outer_id}));
        }
        cloned_val_cap = ast.finishNary(Code::OP_LIST, m_ast->getSelection(src_val_cap));
    }

    // Materialize reference captures as OP_LIST of OP_IDENTIFIER(captured_sym)
    ParseNode src_ref_cap = m_ast->refCapList(pn);
    ParseNode cloned_ref_cap = nullptr;
    if(src_ref_cap != nullptr){
        const size_t ref_frame = m_ast->getRefCapFrame(src_ref_cap);
        const size_t nref = m->symbol_table.numRefCap(ref_frame);
        if(nref > 0){
            ast.prepareNary();
            for(size_t i = 0; i < nref; i++){
                const size_t sym_idx = m->symbol_table.refCapSymIndex(ref_frame, i);
                Symbol* orig_sym = m->symbol_table.symbols[sym_idx]->getOriginalSymbol();
                symbol_info[globalSymbolId(orig_sym)].captured_by_ref = true;
                ParseNode ref_id = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(pn));
                ast.setSym(ref_id, orig_sym);
                ast.addNaryChild(ref_id);
            }
            cloned_ref_cap = ast.finishNary(Code::OP_LIST, m_ast->getSelection(src_ref_cap));
        }
    }

    ParseNode cloned_params = clone(m_ast->paramList(pn));
    ParseNode cloned_body = clone(m_ast->body(pn));

    ast.prepareNary();
    ast.addNaryChild(cloned_val_cap);
    ast.addNaryChild(cloned_ref_cap);
    ast.addNaryChild(cloned_params);
    ast.addNaryChild(cloned_body);
    ParseNode cloned_name = nullptr;
    if(op == Code::OP_ALGORITHM){
        ParseNode cloned_ret = clone(m_ast->algRetType(pn));
        cloned_name = clone(m_ast->algName(pn));
        ast.addNaryChild(cloned_ret);
        ast.addNaryChild(cloned_name);
    }
    ParseNode cloned = ast.finishNary(op, m_ast->getSelection(pn));
    ast.setInferredType(cloned, cloneType(*m_ts, *m_vs, m_ast->getInferredType(pn)));

    if(cloned_name != nullptr && ast.getOp(cloned_name) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(cloned_name))
            symbol_info[globalSymbolId(sym)].cloned_alg = cloned;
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
    ast.setInferredType(cloned, cloneType(*m_ts, *m_vs, m_ast->getInferredType(pn)));

    return cloned;
}

ParseNode Linker::cloneSymbol(ParseNode pn) {
    if(m_ast->getInferredType(pn) == TypeSystem::MODULE) return nullptr;
    Symbol* sym = m_ast->getSym(pn);
    if(sym == nullptr) return nullptr;
    Symbol* original_sym = sym->getOriginalSymbol();
    if(original_sym->type == TypeSystem::MODULE) return nullptr;
    if(original_sym->module_id >= module_resources.size()) return nullptr;
    ModuleSharedResources* orig_rsc = module_resources[original_sym->module_id];
    if(!orig_rsc || !orig_rsc->symbol_table.isLocal(original_sym)) return nullptr;

    ParseNode cloned = ast.addTerminal(Code::OP_IDENTIFIER, m_ast->getSelection(pn));
    ast.setSym(cloned, original_sym);
    ast.setInferredType(cloned, cloneType(orig_rsc->ts, orig_rsc->vs, original_sym->type));
    if(original_sym->value != ValueSystem::UNKNOWN)
        setSimplification(cloned, vs.clone(orig_rsc->vs, original_sym->value));

    return cloned;
}

ParseNode Linker::cloneValue(ParseNode pn) {
    ParseNode cloned = ast.addTerminal(Code::OP_VALUE, m_ast->getSelection(pn));
    ast.setInferredType(cloned, cloneType(*m_ts, *m_vs, m_ast->getInferredType(pn)));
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

TypeIndex Linker::cloneType(const TypeSystem& src_ts, const ValueSystem& src_vs, TypeIndex src_type) {
    switch(src_ts.getTypeKindIndex(src_type)){
        case TKI_Bool: return TypeSystem::BOOLEAN;
        case TKI_DenseMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_DenseMatrix);
        case TKI_Scalar: return src_type;
        case TKI_SparseMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_SparseMatrix);
        case TKI_String: return TypeSystem::STRING;
        case TKI_SymBool: return TypeSystem::SYMBOLIC_BOOL;
        case TKI_SymMatrix: return ts.matrix(cloneType(src_ts, src_vs, src_ts.matEType(src_type)), vs.clone(src_vs, src_ts.matRows(src_type)), vs.clone(src_vs, src_ts.matCols(src_type)), TKM_SymMatrix);
        case TKI_Unknown: return TypeSystem::UNKNOWN;
        case TKI_Void: return TypeSystem::VOID;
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
    auto& info = symbol_info[globalSymbolId(sym)];
    size_t encoded = raw;
    if(function_depth > 0){
        encoded = info.captured_by_ref
            ? (Code::ParseTree::SLOT_LOCAL_CELL | raw)
            : (Code::ParseTree::SLOT_LOCAL | raw);
    }
    info.stack_slot = encoded;
    return encoded;
}

void Linker::assignOffsets(ParseNode pn) noexcept {
    if(pn == nullptr) return;

    switch(ast.getOp(pn)){
        case Code::OP_ALGORITHM: assignAlgorithmOffsets(pn); break;
        case Code::OP_CALL: assignCallOffsets(pn); break;
        case Code::OP_DEFINITE_INTEGRAL: assignDefiniteIntegralOffsets(pn); break;
        case Code::OP_DERIVATIVE: assignDerivativeOffsets(pn); break;
        case Code::OP_ELEMENTWISE_ASSIGNMENT: assignElementwiseOffsets(pn); break;
        case Code::OP_LAMBDA: assignAlgorithmOffsets(pn); break;
        case Code::OP_EQUAL:{
            if(ast.getNumArgs(pn) > 1) assignOffsets(ast.arg<1>(pn));
            ParseNode lhs = ast.arg<0>(pn);
            if(lhs != nullptr && ast.getOp(lhs) == Code::OP_IDENTIFIER){
                if(const Symbol* sym = ast.getSym(lhs))
                    ast.setNumArgs(lhs, allocSlot(sym));
            }
            break;
        }

        case Code::OP_LET:{
            if(ast.getNumArgs(pn) > 2) assignOffsets(ast.arg<2>(pn));
            ParseNode lhs = ast.arg<0>(pn);
            if(lhs != nullptr && ast.getOp(lhs) == Code::OP_IDENTIFIER){
                if(const Symbol* sym = ast.getSym(lhs))
                    ast.setNumArgs(lhs, allocSlot(sym));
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

        case Code::OP_PARTIAL: assignDerivativeOffsets(pn); break;
        case Code::OP_PRODUCT: assignBigOpOffsets(pn); break;
        case Code::OP_RANGED_FOR: assignRangedForOffsets(pn); break;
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
                const size_t slot = symbol_info[globalSymbolId(sym)].stack_slot;
                if(slot != NONE) ast.setNumArgs(pn, slot);
            }
            break;
        }

        default: for(size_t i = 0; i < ast.getNumArgs(pn); i++) assignOffsets(ast.arg(pn, i));
    }
}

void Linker::assignAlgorithmOffsets(ParseNode pn) noexcept {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_ALGORITHM || op == Code::OP_LAMBDA);

    // 1. Allocate the algorithm's own variable slot in the enclosing scope
    if(op == Code::OP_ALGORITHM){
        ParseNode name = ast.algName(pn);
        if(name != nullptr && ast.getOp(name) == Code::OP_IDENTIFIER){
            if(const Symbol* sym = ast.getSym(name))
                ast.setNumArgs(name, allocSlot(sym));
        }
    }

    // 2. Resolve outer capture expressions in the enclosing scope
    ParseNode val_caps = ast.valCapList(pn);
    const size_t nval = (val_caps != nullptr) ? ast.getNumArgs(val_caps) : 0;
    for(size_t i = 0; i < nval; i++){
        ParseNode pair = ast.arg(val_caps, i);
        if(pair != nullptr) assignOffsets(ast.rhs(pair));
    }

    ParseNode ref_caps = ast.refCapList(pn);
    const size_t nref = (ref_caps != nullptr) ? ast.getNumArgs(ref_caps) : 0;
    for(size_t i = 0; i < nref; i++){
        assignOffsets(ast.arg(ref_caps, i));
    }

    // 3. Enter the function's local frame
    const size_t saved_local_size = local_stack_size;
    local_stack_size = 0;
    function_depth++;

    // 3a. Bind parameters at local slots [0 .. nparams - 1]
    ParseNode params = ast.paramList(pn);
    const size_t nparams = (params != nullptr) ? ast.getNumArgs(params) : 0;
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

    // 3b. Bind by-value captures at local slots [nparams .. nparams + nval - 1]
    for(size_t i = 0; i < nval; i++){
        ParseNode pair = ast.arg(val_caps, i);
        if(pair == nullptr) continue;
        ParseNode inner_id = ast.lhs(pair);
        if(inner_id != nullptr && ast.getOp(inner_id) == Code::OP_IDENTIFIER){
            if(const Symbol* sym = ast.getSym(inner_id)){
                const size_t slot = allocSlot(sym);
                ast.setNumArgs(inner_id, slot);
            }
        }
    }

    // 3c. Map non-global by-reference captures to upvalue slots (saving outer mappings)
    std::vector<std::pair<size_t, size_t>> saved_upval_mappings;
    size_t upval_idx = 0;
    for(size_t i = 0; i < nref; i++){
        ParseNode ref_id = ast.arg(ref_caps, i);
        if(ref_id == nullptr) continue;
        const uint32_t outer_encoded = static_cast<uint32_t>(ast.getNumArgs(ref_id));
        const uint32_t outer_kind = outer_encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
        if(outer_kind == Code::ParseTree::SLOT_GLOBAL) continue;
        if(const Symbol* sym = ast.getSym(ref_id)){
            const size_t sym_id = globalSymbolId(sym);
            auto& info = symbol_info[sym_id];
            if(info.stack_slot != NONE) saved_upval_mappings.push_back({sym_id, info.stack_slot});
            info.stack_slot = Code::ParseTree::SLOT_UPVALUE | upval_idx++;
        }
    }

    // 3d. Assign offsets for default parameter expressions inside the closure's capture scope
    for(size_t i = 0; i < nparams; i++){
        ParseNode param = ast.arg(params, i);
        if(param != nullptr && ast.getOp(param) == Code::OP_EQUAL)
            assignOffsets(ast.rhs(param));
    }

    // 3e. Assign offsets for body
    assignOffsets(ast.body(pn));

    // 4. Restore outer upvalue mappings and enclosing frame
    for(const auto& [sym_id, prev_slot] : saved_upval_mappings)
        symbol_info[sym_id].stack_slot = prev_slot;
    function_depth--;
    local_stack_size = saved_local_size;
}

void Linker::assignCallOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_CALL);
    ParseNode called = ast.arg<0>(pn);
    if(called != nullptr && ast.getOp(called) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(called)){
            ParseNode alg = symbol_info[globalSymbolId(sym)].cloned_alg;
            if(alg != nullptr &&
               ast.valCapList(alg) == nullptr &&
               ast.refCapList(alg) == nullptr){
                ast.setNodeRef(called, alg);
            }else{
                assignOffsets(called);
                ast.clearFlag(called);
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

void Linker::assignDefiniteIntegralOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_DEFINITE_INTEGRAL);
    assignOffsets(ast.arg<1>(pn));
    assignOffsets(ast.arg<2>(pn));

    const size_t saved_stack_size = activeStackSize();
    ParseNode var = ast.arg<0>(pn);
    if(var != nullptr && ast.getOp(var) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(var))
            ast.setNumArgs(var, allocSlot(sym));
    }
    assignOffsets(ast.arg<3>(pn));
    activeStackSize() = saved_stack_size;
}

void Linker::assignDerivativeOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_DERIVATIVE || ast.getOp(pn) == Code::OP_PARTIAL);
    if(ast.arg<2>(pn) != nullptr) assignOffsets(ast.arg<2>(pn));

    const size_t saved_stack_size = activeStackSize();
    ParseNode id = ast.arg<1>(pn);
    if(id != nullptr && ast.getOp(id) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(id))
            ast.setNumArgs(id, allocSlot(sym));
    }
    assignOffsets(ast.arg<0>(pn));
    activeStackSize() = saved_stack_size;
}

void Linker::assignElementwiseOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_ELEMENTWISE_ASSIGNMENT);
    ParseNode lhs = ast.lhs(pn);
    if(lhs == nullptr || ast.getOp(lhs) != Code::OP_SUBSCRIPT_ACCESS) return;

    assignOffsets(ast.arg<0>(lhs));

    const size_t saved_stack_size = activeStackSize();
    const size_t nsubs = ast.getNumArgs(lhs) - 1;
    for(size_t i = 0; i < nsubs; i++){
        ParseNode sub = ast.arg(lhs, i + 1);
        if(sub != nullptr && ast.getOp(sub) == Code::OP_IDENTIFIER){
            if(const Symbol* sym = ast.getSym(sub))
                ast.setNumArgs(sub, allocSlot(sym));
        }else{
            assignOffsets(sub);
        }
    }
    assignOffsets(ast.rhs(pn));
    activeStackSize() = saved_stack_size;
}

void Linker::assignRangedForOffsets(ParseNode pn) noexcept {
    assert(ast.getOp(pn) == Code::OP_RANGED_FOR);
    assignOffsets(ast.arg<1>(pn));

    const size_t saved_stack_size = activeStackSize();
    ParseNode var_id = ast.arg<0>(pn);
    if(var_id != nullptr && ast.getOp(var_id) == Code::OP_IDENTIFIER){
        if(const Symbol* sym = ast.getSym(var_id))
            ast.setNumArgs(var_id, allocSlot(sym));
    }
    assignOffsets(ast.arg<2>(pn));
    activeStackSize() = saved_stack_size;
}

}  // namespace Forscape
