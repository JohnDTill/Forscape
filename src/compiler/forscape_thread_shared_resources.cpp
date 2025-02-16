#include "forscape_thread_shared_resources.h"

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(parse_tree) {}

#ifndef NDEBUG
ModuleSharedResources::~ModuleSharedResources() {
    std::cout << "Resources released" << std::endl;
}
#endif

}
