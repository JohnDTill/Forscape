#ifndef LOCAL_STATIC_EVAL_H
#define LOCAL_STATIC_EVAL_H

// DO THIS
// - Turn the parse tree to some AST, while evaluating it
// - Collect information for the IDE in a thread-safe manner
//   - Gated on completion?

#include <forscape_common.h>
#include "forscape_thread_shared_resources.h"

namespace Forscape {

class ModuleSharedResources;

namespace LocalStaticEvaluator {

void compile(RefCountedModuleSharedResources resources);

}

}

#endif  // #define LOCAL_STATIC_EVAL_H
