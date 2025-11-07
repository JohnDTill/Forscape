#ifndef FORSCAPE_PROGRAM_DATA_H
#define FORSCAPE_PROGRAM_DATA_H

#include "ast_template.h"
#include "forscape_common.h"
#include <forscape_runtime_workspace.h>
#include <readerwriterqueue/readerwriterqueue.h>

namespace Forscape {

struct ProgramData {
private:
    std::vector<bool> is_module_initialised;
    const std::vector<const ModuleSharedResources*> module_resources;

public:
    moodycamel::ReaderWriterQueue<Message> msg_queue;
    Workspace workspace;
    Ast::Stmt* ast_root = nullptr;
    const Ast::Value* ret_val;

    ProgramData(
        const std::vector<RefCountedModuleSharedResources>& modules,
        const std::vector<const ModuleSharedResources*>& rsc_map,
        size_t max_module_id);
    bool isModuleInitialised(size_t module_id) const noexcept;
    void setModuleInitialised(size_t module_id) noexcept;
    const ModuleSharedResources* getModuleResources(size_t module_id) noexcept;
};

}

#endif  // #define FORSCAPE_PROGRAM_DATA_H
