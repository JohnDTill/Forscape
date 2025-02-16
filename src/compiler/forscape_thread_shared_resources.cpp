#include "forscape_thread_shared_resources.h"

namespace Forscape {

void ModuleSharedResources::release() noexcept {
    mutex.lock();
    const bool should_delete = !has_two_owners;
    has_two_owners = false;
    mutex.unlock();

    if(should_delete) delete this;
}

}
