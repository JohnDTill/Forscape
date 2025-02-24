#include "forscape_thread_shared_resources.h"

namespace Forscape {

ModuleSharedResources::ModuleSharedResources() noexcept
    : symbol_table(parse_tree), cas_ctx(KiCAS2::createContext()) {}

ModuleSharedResources::~ModuleSharedResources() {
    #ifndef NDEBUG
    std::cout << "Resources released" << std::endl;
    #endif

    KiCAS2::freeContext(cas_ctx);
}

}
