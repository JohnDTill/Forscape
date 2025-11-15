#ifndef FORSCAPE_RUNTIME_HEAP_H
#define FORSCAPE_RUNTIME_HEAP_H

#include "ast_template.h"
#include <forscape_common.h>

namespace Forscape {

typedef size_t UpvalueIndex;

class Symbol;

class Heap {
public:
    UpvalueIndex createUpvalue(Ast::Value* value  DEBUG_PARAM(const Symbol* debug_symbol));
    Ast::Value* getUpvalue(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol));
    Ast::Value*& getLUpvalue(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol));
    void setUpvalue(UpvalueIndex index, Ast::Value* value  DEBUG_PARAM(const Symbol* debug_symbol));
    void increaseRefCount(UpvalueIndex index  DEBUG_PARAM(const Symbol* debug_symbol)) noexcept;

private:
    struct UpvalueInfo {
        Ast::Value* value;
        size_t reference_count = 1;

        DEBUG_ONLY( const Symbol* debug_symbol = nullptr; )
    };

    std::vector<UpvalueInfo> upvalues;
    std::vector<UpvalueIndex> available_upvalue_indices;
};

}

#endif  // #define FORSCAPE_RUNTIME_HEAP_H
