#include "expr_add.h"

#include "expr_literal.h"
#include "type_big_int.h"
#include "type_big_rat.h"
#include "type_float.h"
#include "type_native_pos_rat.h"
#include "value_big_int.h"
#include "value_big_rat.h"
#include "value_float.h"
#include "value_native_pos_rat.h"

namespace Forscape {

namespace Ast {

Expr* Add::compile(CompilerEnv& env) {
    for(size_t i = 0; i < args.size(); i++) args[i] = args[i]->compile(env);
    foldConstants(args);

    switch (args.size()) {
        case 0: assert(false); return nullptr;
        case 1: return args.front();
        default: return this;
    }
}

Value* Add::interpretValue(ProgramData& runtime_env) {
    assert(false);
    return nullptr;  // DO THIS
}

void Add::foldConstants(std::vector<Expr*>& args) {
    size_t constant_index = std::numeric_limits<size_t>::max();
    for(size_t i = 0; i < args.size(); i++) if(Value* v = args[i]->constantValue()) if(v->isAddable()) {
        constant_index = i;
        break;
    }
    if(constant_index == std::numeric_limits<size_t>::max()) return;

    Value* constant_val = args[constant_index]->constantValue();
    for(size_t i = constant_index+1; i < args.size(); i++) if(Value* v = args[i]->constantValue()) if(v->isAddable()) {
        constant_val = foldConstants(constant_val, v);
        args[i] = nullptr;
    }
    dynamic_cast<Literal*>(args[constant_index])->value = constant_val;

    args.erase(std::remove(args.begin(), args.end(), nullptr), args.end());
}

Value* Add::foldConstants(Value* lhs, Value* rhs) {
    assert(lhs->isAddable());
    assert(rhs->isAddable());

    if(lhs->type() == FLOAT_TYPE || rhs->type() == FLOAT_TYPE){
        return new Float(lhs->toFloat() + rhs->toFloat());
    }

    // DO THIS: finish dispatch
    assert(false);
    return nullptr;
}

}

}
