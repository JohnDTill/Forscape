#include "forscape_project.h"

#include "forscape_serial.h"
#include "typeset_model.h"
#include <fstream>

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

std::pair<ImportResult, Module*> Project::getImport(
        const std::filesystem::path& callee_path, std::string_view import_str) {
    // Absolute path
    std::filesystem::path path = callee_path / std::filesystem::u8path(import_str);
    if(!path.has_extension()) path.replace_extension(".π");
    auto [it, was_inserted] = loaded_modules.insert({path, nullptr});
    auto& module_map_entry = it->second;  // Do a one map operation, and use entry for the remainder of function
    if(!was_inserted) return std::make_pair(Success, module_map_entry);

    std::ifstream in(path);
    if(!in.is_open()) return std::make_pair(FileNotFound, nullptr);

    // The path is required to be lexically normal, which is the same as canonical except
    // that symlinks are not resolved, which requires reading from disk. We only pay this
    // cost after confirming the file is not loaded and does exist.
    assert(path == path.lexically_normal());
    std::filesystem::path canonical_path = std::filesystem::canonical(path);
    auto canonical_it = it;
    auto& canonical_module_map_entry = canonical_it->second;
    const bool followed_symlink = (canonical_path != path);
    if(followed_symlink){
        auto [canonical_it, was_inserted] = loaded_modules.insert({canonical_path, nullptr});
        if(!was_inserted){
            //This file was already loaded using the canonical path
            module_map_entry = canonical_module_map_entry;
            return std::make_pair(Success, module_map_entry);
        }
    }

    std::stringstream buffer;
    buffer << in.rdbuf();

    std::string src = buffer.str();
    src.erase( std::remove(src.begin(), src.end(), '\r'), src.end() );

    if(!Forscape::isValidSerial(src)){
        loaded_modules.erase(it);
        if(followed_symlink) loaded_modules.erase(canonical_it);

        return std::make_pair(FileCorrupted, nullptr);
    }else{
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = canonical_path;
        discovered_files.push_back(model);

        Module* module = new Module(*model, *this);
        module_map_entry = canonical_module_map_entry = module;

        return std::make_pair(Success, module);
    }
}

}
