#include "forscape_project.h"

namespace Forscape {

void Project::reparse(const std::vector<Module*> edited_modules) {
    // Identify modules which import edited files, recursively, and allowing for cyclical imports
    const std::vector<Module*> dependent_modules = identifyDependentModules(edited_modules);

    // Prepare affected modules for repeating whole-project steps
    for(Module* affected_module : dependent_modules) affected_module->resetOnAffected();

    // Prepare edited modules for rescanning by resetting their state, including
    // where other unaffected modules recorded usage by edited modules.
    for(Module* edited_module : edited_modules) edited_module->resetOnEdit();

    // Reparse edited modules
    for(Module* edited_module : edited_modules) edited_module->runCompilerLocalStages();

    // Repeat module reference resolution
    for(Module* affected_module : dependent_modules) affected_module->runExternalReferenceResolution();

    // Start a thread for later compiler stages, to run in parallel with the GUI thread
    // DO THIS
}

std::vector<Module*> Project::identifyDependentModules(const std::vector<Module*>& edited_modules) const {
    std::vector<Module*> dependent_modules;
    for(Module* module : edited_modules) module->discoverDependentModules(dependent_modules);
    for(Module* module : dependent_modules) module->resetDependencyCache();

    return dependent_modules;
}

}
