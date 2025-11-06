#include "forscape_runtime_heap.h"
#include "forscape_symbol.h"

namespace Forscape {

UpvalueIndex Heap::createUpvalue(const Ast::Value* value  DEBUG_PARAM(const Symbol* debug_symbol)){
    UpvalueIndex upvalue_index;
    if(available_upvalue_indices.empty()){
        upvalue_index = upvalues.size();
        upvalues.resize(upvalue_index + 1);
    }else{
        upvalue_index = available_upvalue_indices.back();
        available_upvalue_indices.pop_back();
    }

    UpvalueInfo& info = upvalues[upvalue_index];
    info.value = value;
    DEBUG_ONLY( info.debug_symbol = debug_symbol; )

    return upvalue_index;
}

const Ast::Value* Heap::getUpvalue(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol)){
    assert(index < upvalues.size());
    const UpvalueInfo& info = upvalues[index];
    assert(debug_symbol == info.debug_symbol);

    return info.value;
}

const Ast::Value*& Heap::getLUpvalue(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol)){
    assert(index < upvalues.size());
    UpvalueInfo& info = upvalues[index];
    assert(debug_symbol == info.debug_symbol);

    return info.value;
}

void Heap::setUpvalue(UpvalueIndex index, const Ast::Value* value  DEBUG_PARAM(const Symbol* debug_symbol)){
    assert(index < upvalues.size());
    UpvalueInfo& info = upvalues[index];
    assert(debug_symbol == info.debug_symbol);

    info.value = value;
}

void Heap::increaseRefCount(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol)) noexcept {
    assert(index < upvalues.size());
    UpvalueInfo& info = upvalues[index];
    assert(debug_symbol == info.debug_symbol);

    info.reference_count++;
}

}
