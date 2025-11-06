#include "forscape_program_data.h"

#include <forscape_message.h>

namespace Forscape {

ProgramData::ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id)
        : module_resources(rsc_map), workspace(modules, module_resources, max_module_id) {
    is_module_initialised.resize(max_module_id + 1, false);
    module_resources.resize(max_module_id + 1, nullptr);
    for(const RefCountedModuleSharedResources& rsc : modules)
        if(rsc.get() != nullptr)
            module_resources[rsc->module_id] = rsc.get();
}

bool ProgramData::isModuleInitialised(size_t module_id) const noexcept {
    assert(module_id < is_module_initialised.size());
    return is_module_initialised[module_id];
}

void ProgramData::setModuleInitialised(size_t module_id) noexcept {
    assert(module_id < is_module_initialised.size());
    is_module_initialised[module_id] = true;
}

const ModuleSharedResources* ProgramData::getModuleResources(size_t module_id) noexcept {
    assert(module_id < module_resources.size());
    assert(module_resources[module_id] != nullptr);

    return module_resources[module_id];
}

}
