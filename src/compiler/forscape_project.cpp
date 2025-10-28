#include "forscape_project.h"

#include "forscape_message.h"
#include "forscape_serial.h"
#include "typeset_model.h"
#include <fstream>

#include "05_global_static_eval.h"
#include "06_interpreter.h"

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

Project::Project()
    : program_data(new ProgramData) {}

void Project::clear() noexcept {
    // No need for cleanup - we can dump everything and start over
    for(auto& it : loaded_modules) delete it.second;
    loaded_modules.clear();
    modules_not_on_disk.clear();
    all_modules.clear();
    modules_list.clear();
    discovered_files.clear();
}

bool Project::hasTimePassedSinceParse(double t) const noexcept {
    return std::chrono::duration<double>(
                std::chrono::steady_clock::now() - parse_time).count() > t;
}

const std::vector<Module*>& Project::openProject(Typeset::Model& entry_file) {
    clear();
    project_entry_point = new Module(entry_file, *this);
    if(entry_file.isSavedToDisk()){
        assert(std::filesystem::canonical(entry_file.path) == entry_file.path);
        loaded_modules[entry_file.path] = project_entry_point;
    }else{
        modules_not_on_disk.insert({&entry_file, project_entry_point});
    }

    registerModule(project_entry_point);
    reparse({project_entry_point});
    discovered_files.push_back(project_entry_point);

    return discovered_files;
}

void Project::addFiles(const std::vector<Typeset::Model*>& files) {
    std::vector<Module*> new_modules;
    for(Typeset::Model* model : files){
        assert(!model->path.empty());
        assert(std::filesystem::canonical(model->path) == model->path);
        auto [it, was_inserted] = loaded_modules.insert({model->path, nullptr});
        if(!was_inserted) continue;
        auto& module_map_entry = it->second;  // Do a one map operation, and use entry for the remainder of function

        Module* module = new Module(*model, *this);
        module_map_entry = module;
        registerModule(module);
        new_modules.push_back(module);

        // Don't update discovered file list
    }

    if(!new_modules.empty()) reparse(new_modules);
}

Module& Project::addFileNotOnDisk(Typeset::Model& model) {
    Module* module = new Module(model, *this);
    assert(modules_not_on_disk.find(&model) == modules_not_on_disk.end());
    modules_not_on_disk.insert({&model, module});
    registerModule(module);

    return *module;
}

void Project::processSavedModel(Typeset::Model* model) {
    auto it = modules_not_on_disk.find(model);
    assert(it != modules_not_on_disk.end());
    Module* module = it->second;
    modules_not_on_disk.erase(it);

    assert(!model->path.empty());
    assert(std::filesystem::canonical(model->path) == model->path);
    auto [_, was_inserted] = loaded_modules.insert({model->path, module});
    assert(was_inserted);

    assert(doesModuleExist(module));
}

void Project::reparse(const std::vector<Module*>& edited_modules) {
    parse_counter++;  // This signals the global computation thread(s) to stop

    parse_time = std::chrono::steady_clock::now();

    // Identify modules which import edited files, recursively, and allowing for cyclical imports
    std::vector<Module*> dependent_modules = identifyDependentModules(edited_modules);

    // Prepare affected modules for repeating whole-project steps
    for(Module* affected_module : dependent_modules) affected_module->resetOnAffected();

    // Prepare edited modules for rescanning by resetting their state, including
    // where other unaffected modules recorded usage by edited modules.
    for(Module* edited_module : edited_modules) edited_module->resetOnEdit();

    // Reparse edited modules
    const size_t discovered_before_reparse = discovered_files.size();
    for(Module* edited_module : edited_modules) edited_module->runCompilerLocalStages();

    // Parse discovered files (this can grow while iterating)
    for(size_t i = discovered_before_reparse; i < discovered_files.size(); i++)
        discovered_files[i]->runCompilerLocalStages();
    dependent_modules.insert(dependent_modules.end(), discovered_files.cbegin(), discovered_files.cend());

    // Repeat module reference resolution
    for(Module* affected_module : dependent_modules) affected_module->runExternalReferenceResolution();

    // Run local stages (DO THIS: this is naff. It should be fully independent and run in the local
    // stage as before, but I've violated that by using inter-module links here)
    for(Module* edited_module : dependent_modules) edited_module->compileLocal();

    // Start threads for each altered module, to run in parallel with the GUI thread
    std::vector<RefCountedModuleSharedResources> resources;
    resources.reserve(all_modules.size());
    for(Module* module : all_modules) resources.push_back(module->shared_resources);

    // Start a thread for the whole program, to run in parallel with the GUI thread
    program_data = std::make_shared<ProgramData>();
    mapModuleDataToProgramData();

    std::thread global_compile_thread(GlobalStaticEvaluator::compile,
        &parse_counter, program_data, project_entry_point->shared_resources.get(), resources);
    global_compile_thread.detach();
}

void Project::run() {
    std::thread program_thread(Interpreter::run, program_data);
    program_thread.detach();
}

void Project::removeModules(const std::vector<Module*>& removed_modules) {
    std::vector<Module*> rescan_list;
    for(Module* module : removed_modules) module->identified_dependent = true;

    for(Module* module : removed_modules){
        assert(!isEntryPoint(module));

        // This should not be pending file discovery
        assert(std::find(discovered_files.cbegin(), discovered_files.cend(), module)
               == discovered_files.cend());

        module->breakImportLinks();

        const std::filesystem::path& path = module->source_file_document.path;
        if(path.empty()){
            const bool success = modules_not_on_disk.erase(&module->source_file_document);
            assert(success);
        }else{
            assert(loaded_modules.find(path) != loaded_modules.end());
            loaded_modules.erase(path);

            // Erasing modules is a pain because of the possibility of stale paths.
            // We'll clean up now...

            // Delete any non-canonical paths. We could link non-canonical paths
            // to canonical paths somehow when we build them, but it hardly seems
            // worth it.
            for(auto it = loaded_modules.cbegin(); it != loaded_modules.cend();) {
                if(path == std::filesystem::canonical(it->first)) {
                    it = loaded_modules.erase(it);
                }else{
                    ++it;
                }
            }

            // Other modules scanner stages created references to this module. We could
            // move module resolution later in the process, but tackling it at the scan
            // stage is nice. We need to re-scan all impacted files.
            module->resetOnAffected();
            for(Module* affected_module : module->imported_by){
                if(affected_module->identified_dependent) continue;
                affected_module->identified_dependent = true;
                affected_module->resetOnEdit();
                rescan_list.push_back(affected_module);
            }
        }
    }

    reparse(rescan_list);
}

const std::vector<Module*>& Project::getDiscoveredFiles() const noexcept {
    return discovered_files;
}

void Project::clearDiscoveredFileList() noexcept {
    discovered_files.clear();
}

bool Project::isEntryPoint(const Module* module) const noexcept {
    return module == project_entry_point;
}

const Module& Project::entryPoint() const noexcept {
    return *project_entry_point;
}

bool Project::hasEntryPoint() const noexcept {
    return project_entry_point != nullptr;
}

Module* Project::getModule(const std::filesystem::path& path) const noexcept {
    assert(!path.empty());
    const auto it = loaded_modules.find(path);
    return (it == loaded_modules.end()) ? nullptr : it->second;
}

Module* Project::getModule(const Typeset::Model* model) const noexcept {
    if(model->isSavedToDisk()) return getModule(model->path);
    assert(modules_not_on_disk.find(model) != modules_not_on_disk.end());
    return modules_not_on_disk.find(model)->second;
}

Module* Project::getModule(size_t module_id) noexcept {
    assert(module_id < modules_list.size());
    assert(all_modules.find(modules_list[module_id]) != all_modules.end());  // Cannot request a deleted module

    return modules_list[module_id];
}

bool Project::doesModuleExist(Module* module) const noexcept {
    return all_modules.find(module) != all_modules.cend();
}

const std::unordered_set<Module*>& Project::allModules() const noexcept {
    return all_modules;
}

void Project::rename(const std::filesystem::path& before, const std::filesystem::path& after){
    const auto old_entry = loaded_modules.find(before);
    if(old_entry == loaded_modules.end()) return;

    const auto [new_entry, was_inserted] = loaded_modules.insert({after, nullptr});
    if(!was_inserted) return;

    std::filesystem::rename(before, after);

    Module* module = old_entry->second;
    new_entry->second = module;
    loaded_modules.erase(old_entry);

    module->source_file_document.path = after;

    emit filenameChange(*module);
}

void Project::respondToDeletion(const std::vector<Module*>& deleted_modules) {
    std::vector<Module*> dependent_modules = identifyDependentModules(deleted_modules);

    for(Module* module : deleted_modules){
        assert(module != project_entry_point);

        if(module->source_file_document.isSavedToDisk())
            loaded_modules.erase(module->path());
        else
            modules_not_on_disk.erase(&module->source_file_document);
        all_modules.erase(module);
    }

    reparse(dependent_modules);
}

bool Project::getThreadMessage(Message& msg_out) noexcept {
    return program_data->msg_queue.try_dequeue(msg_out);
}

void Project::registerModule(Module* module) noexcept {
    module->module_id = modules_list.size();
    module->shared_resources->module_id = module->module_id;
    modules_list.push_back(module);
    const auto [it, success] = all_modules.insert(module);
    assert(success);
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
    std::filesystem::path path = (callee_path / std::filesystem::u8path(import_str)).lexically_normal();
    if(!path.has_extension()) path.replace_extension(".π");

    auto [it, was_inserted] = loaded_modules.insert({path, nullptr});
    auto& module_map_entry = it->second;  // Do a one map operation, and use entry for the remainder of function
    if(!was_inserted){
        assert(module_map_entry != nullptr);

        return std::make_pair(Success, module_map_entry);
    }

    std::ifstream in(path);
    if(!in.is_open()){
        loaded_modules.erase(it);

        return std::make_pair(FileNotFound, nullptr);
    }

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
            // This file was already loaded using the canonical path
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

        Module* module = new Module(*model, *this);
        registerModule(module);
        discovered_files.push_back(module);
        module_map_entry = canonical_module_map_entry = module;

        return std::make_pair(Success, module);
    }
}

void Project::mapModuleDataToProgramData() {
    // The asynchronous thread scheduling philosophy means multiple interpreter instances may simultaneously
    // access the same ModuleRuntimeInfo. Therefore, ModuleRuntimeInfo must be read-only. We need a way to map
    // Module + Symbol => SymbolRuntimeInfo.
    //
    // One obvious way is a dictionary, which would work, but have a large constant cost.
    // Instead, we can use two layers of indexing to map ModuleIndex + SymbolIndex => GlobalIndex which does not
    // follow Symbol aliases, then a second map GlobalIndex => UniqueIndex which does account for aliasing.
    //
    // The first layer is necessary because the inter-module linking of aliased symbols is allowed to change
    // asynchronously within the lifetime of a ModuleRuntimeInfo, so the UniqueIndex cannot be written
    // on the Symbol. However, the ModuleIndex will never change in the Module lifetime, and
    // the ModuleRuntimeInfo is finished populating the symbol table, so
    // ModuleIndex + SymbolIndex => GlobalIndex is possible.

    // Create a mapping from module symbol indices to a global index
    std::vector<ModuleRuntimeInfo>& module_runtime_info = program_data->module_runtime_info;
    module_runtime_info.resize(modules_list.size());
    size_t num_program_symbols = 0;
    for(Module* module : all_modules){
        ModuleRuntimeInfo& info = module_runtime_info[module->module_id];
        info.rsc = module->shared_resources.get();
        info.symbol_offset = num_program_symbols;
        num_program_symbols += module->symbols().size();
    }
    std::vector<size_t> map_from_original_symbols_to_runtime_info_slots;
    map_from_original_symbols_to_runtime_info_slots.resize(num_program_symbols, NONE);
        // Create a mapping from symbol global index to a single slot shared for all aliases
    program_data->symbol_to_runtime_info_map.resize(num_program_symbols);
    size_t num_unique_symbols = 0;
    for(Module* aliased_module : all_modules){
        const size_t aliased_module_offset = module_runtime_info[aliased_module->module_id].symbol_offset;
        for(size_t aliased_symbol_index = 0;
            aliased_symbol_index < aliased_module->symbols().size();
            aliased_symbol_index++){
            const Symbol* aliased_symbol = &aliased_module->symbols()[aliased_symbol_index];
            if(aliased_symbol->type == 0) continue;  // References to modules aren't included
            const size_t aliased_global_index = aliased_module_offset + aliased_symbol_index;

            const Symbol* original_symbol = aliased_symbol->getOriginalSymbol();
            const size_t original_module_index = original_symbol->module_id;
            const size_t original_module_offset = module_runtime_info[original_module_index].symbol_offset;
            const size_t original_symbol_index = getModule(original_module_index)->symTable().getIndex(original_symbol);
            const size_t original_global_index = original_module_offset + original_symbol_index;

            if(map_from_original_symbols_to_runtime_info_slots[original_global_index] == NONE)
                map_from_original_symbols_to_runtime_info_slots[original_global_index] =
                    num_unique_symbols++;

            program_data->symbol_to_runtime_info_map[aliased_global_index]
                = map_from_original_symbols_to_runtime_info_slots[original_global_index];
        }
    }
    program_data->symbol_runtime_info.resize(num_unique_symbols);

    // Add additonal information for debugging
    #ifndef NDEBUG
    for(Module* aliased_module : all_modules){
        for(size_t aliased_symbol_index = aliased_module->symbols().size(); aliased_symbol_index-->0;){
            const Symbol& aliased_symbol = aliased_module->symbols()[aliased_symbol_index];
            const size_t unique_index = program_data->getSymbolUniqueIndex(
                aliased_module->module_id, aliased_symbol_index);
            program_data->symbol_runtime_info[unique_index].is_upvalue = aliased_symbol.is_closure_nested;
        }
    }
    #endif
}

}
