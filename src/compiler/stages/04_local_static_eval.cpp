#include "04_local_static_eval.h"

#include "forscape_compiler.h"
#include "ki_cas_native_integer.h"
#include "ki_cas_big_num_wrapper.h"

namespace Forscape {

void LocalStaticEvaluator::compile(RefCountedModuleSharedResources resources) {
    // DO THIS: compile the given resources to the extent possible locally
    // for(;;) if(resources->is_final) break;  // DO THIS: this is an early exit indication

    // Compiler compiler(*resources.get());

    // DO THIS - this depends on sorting out the compiler environment
    // resources->ast_root = resources->ast_root->compile();
    // AstBuilder(resources->ast, *resources.get()).build();
    // AstBuilder builder(resources->ast, *resources.get(), compiler);
    // builder.build();

    // std::string out;
    // AstPrinter(out, resources->ast).print();
    // std::cout << "Built AST:\n" << out << std::endl;

    // compiler.compile();

    // Type checking
    // build a list of constraints
    // iterate the type constraints

    // Constant evaluation

    resources->is_final = true;  // Indicate local compilation has completed
}

}
