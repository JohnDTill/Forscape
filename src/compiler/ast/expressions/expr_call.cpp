#include "expr_call.h"

#include "forscape_program_data.h"

namespace Forscape {

namespace Ast {

Call::Call(
        Expr* l_value,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<std::string_view,Expr*>>& named_args,
        const ParseNodePtr pn)
    : l_value(l_value), positional_args(positional_args), named_args(named_args), pn(pn) {}

Expr* Call::compile(CompilerEnv& env) {
    return this;  // TODO
}

Value* Call::interpretValue(ProgramData& runtime_env) {
    // DO THIS: do this once per program!
    // How do you map from Module + AST node to a unique program entry?
    std::vector<std::pair<KeywordId, Expr*>> named_arg_ids;
    named_arg_ids.reserve(named_args.size());
    for(const auto &[name, expr] : named_args){
        const KeywordId keyword_id = runtime_env.workspace.memoiseKeyword(name);
        named_arg_ids.push_back({keyword_id, expr});
    }

    const Value* called_value = l_value->interpretValue(runtime_env);
    return called_value->call(runtime_env, positional_args, named_arg_ids, pn);
}

}

}
