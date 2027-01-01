#include "forscape_project.h"

#include "forscape_linker.h"
#include "forscape_message.h"
#include "forscape_serial.h"
#include "qgraphvizcall.h"
#include "qt_compatability.h"
#include "typeset_model.h"
#include <fstream>

#include "forscape_vm.h"

#include "forscape_dot_generator.h"

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

Project::Project()
    : program_data(new ProgramData()) {}

Project::~Project() {
    parse_counter->fetch_add(1, std::memory_order_acq_rel);
    stop();
}

void Project::clear() noexcept {
    parse_counter->fetch_add(1, std::memory_order_acq_rel);
    stop();
    // No need for cleanup - we can dump everything and start over
    for(Module* mod : all_modules) delete mod;
    loaded_modules.clear();
    modules_not_on_disk.clear();
    all_modules.clear();
    modules_list.clear();
    discovered_files.clear();
    project_entry_point = nullptr;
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
        assert(std::filesystem::weakly_canonical(model->path) == model->path);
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
    // Signal any in-flight background compilation to bail out cooperatively
    const size_t target_gen = parse_counter->fetch_add(1, std::memory_order_acq_rel) + 1;

    // Ensure any running VM is stopped before mutating module state or replacing program_data
    stop();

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
    dependent_modules.insert(
        dependent_modules.end(),
        discovered_files.cbegin() + static_cast<std::ptrdiff_t>(discovered_before_reparse),
        discovered_files.cend());

    // Repeat module reference resolution
    for(Module* affected_module : dependent_modules) affected_module->runExternalReferenceResolution();

    // Snapshot import IDs onto newly created ModuleSharedResources before handing off to worker thread
    for(Module* edited_module : edited_modules) edited_module->snapshotImportsToSharedResources();
    for(size_t i = discovered_before_reparse; i < discovered_files.size(); i++)
        discovered_files[i]->snapshotImportsToSharedResources();

    std::vector<RefCountedModuleSharedResources> rsc_by_id;
    rsc_by_id.reserve(modules_list.size());
    for(Module* module : modules_list)
        rsc_by_id.push_back(module ? module->shared_resources : nullptr);

    RefCountedModuleSharedResources entry_rsc = project_entry_point
        ? project_entry_point->shared_resources
        : nullptr;

    std::vector<size_t> compile_targets;
    compile_targets.reserve(edited_modules.size() + (discovered_files.size() - discovered_before_reparse) + 1);
    for(Module* edited_module : edited_modules) compile_targets.push_back(edited_module->module_id);
    for(size_t i = discovered_before_reparse; i < discovered_files.size(); i++)
        compile_targets.push_back(discovered_files[i]->module_id);
    if(project_entry_point) compile_targets.push_back(project_entry_point->module_id);

    program_data = std::make_shared<ProgramData>();
    program_data->module_resources = rsc_by_id;

    // Launch lock-free background compilation; holds shared_ptr snapshots so stale threads stay memory-safe
    auto job_counter = parse_counter;
    auto job_program_data = program_data;
    std::thread([job_counter,
                 target_gen,
                 job_program_data,
                 entry_rsc,
                 rsc_by_id = std::move(rsc_by_id),
                 compile_targets = std::move(compile_targets)]() mutable {
        auto isStale = [&]() noexcept {
            return job_counter->load(std::memory_order_acquire) != target_gen;
        };

        std::vector<ModuleSharedResources*> raw_ptrs;
        raw_ptrs.reserve(rsc_by_id.size());
        for(const auto& rsc : rsc_by_id) raw_ptrs.push_back(rsc.get());

        auto compileDfs = [&](auto& self, size_t mod_id) -> void {
            if(isStale() || mod_id >= rsc_by_id.size()) return;
            ModuleSharedResources* rsc = rsc_by_id[mod_id].get();
            if(rsc == nullptr || rsc->isCompiled() || rsc->resolution_status != RS_NotStarted) return;

            rsc->resolution_status = RS_InProgress;
            for(size_t dep_id : rsc->import_module_ids){
                self(self, dep_id);
                if(isStale()) return;
            }

            rsc->compiler.compile(&raw_ptrs, job_counter.get(), target_gen);
            if(isStale()) return;

            rsc->resolution_status = RS_Done;
            rsc->markCompiled();
        };

        for(size_t mod_id : compile_targets){
            compileDfs(compileDfs, mod_id);
            if(isStale()) return;
        }

        if(entry_rsc && !isStale()){
            Linker linker(job_program_data->ast, job_program_data->ts, job_program_data->vs, raw_ptrs);
            linker.link(*entry_rsc);
            if(isStale()) return;
        }

        job_program_data->is_ready.store(true, std::memory_order_release);
        job_program_data->msg_queue.enqueue(Message(MT_CompilationCompleted));
    }).detach();
}

bool Project::run() {
    if(!program_data->is_ready.load(std::memory_order_acquire)) return false;

    stop();

    if(project_entry_point->shared_resources->first_error != nullptr){
        auto err_run = std::make_shared<ProgramData>();
        Message msg(MT_Error);
        msg.payload.error = new Error(*project_entry_point->shared_resources->first_error);
        err_run->msg_queue.enqueue(msg);
        active_run_data = std::move(err_run);
        return true;
    }

    auto run_data = std::make_shared<ProgramData>();
    run_data->module_resources = program_data->module_resources;
    RefCountedModuleSharedResources entry_rsc = project_entry_point->shared_resources;
    active_run_data = run_data;

    std::thread([run_data = std::move(run_data), entry_rsc = std::move(entry_rsc)]() mutable {
        if(run_data->isStopRequested()) return;
        std::vector<ModuleSharedResources*> raw_ptrs;
        raw_ptrs.reserve(run_data->module_resources.size());
        for(const auto& rsc : run_data->module_resources) raw_ptrs.push_back(rsc.get());

        Linker linker(run_data->ast, run_data->ts, run_data->vs, raw_ptrs);
        linker.link(*entry_rsc);

        VirtualMachine::runProgram(std::move(run_data));
    }).detach();
    return true;
}

void Project::stop() noexcept {
    if(active_run_data){
        active_run_data->requestStop();
        active_run_data.reset();
    }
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

Module* Project::getModule(size_t module_id) const noexcept {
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
    if(program_data->msg_queue.try_dequeue(msg_out)){
        if(msg_out.type == MT_CompilationCompleted){
            for(Module* module : all_modules) module->applyDeferredFormats();
        }
        return true;
    }
    if(active_run_data && active_run_data->msg_queue.try_dequeue(msg_out)){
        return true;
    }
    return false;
}

const std::vector<CallFrame>& Project::getStackTrace() const noexcept {
    return active_run_data ? active_run_data->getStackTrace() : program_data->getStackTrace();
}

void Project::showDot() {
    if(!program_data->is_ready.load(std::memory_order_acquire)) return;
    std::string dot_str;
    DotGenerator(*this, *program_data.get(), dot_str).write();

    QGraphvizCall::GraphVizView* view = new QGraphvizCall::GraphVizView();
    view->update(toQString(dot_str));
    view->show();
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
    std::filesystem::path path = (callee_path / utf8ToPath(import_str)).lexically_normal();
    if(!path.has_extension()) path.replace_extension(utf8ToPath(".π"));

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
    const bool followed_symlink = (canonical_path != path);
    if(followed_symlink){
        auto [inserted_it, canon_inserted] = loaded_modules.insert({canonical_path, nullptr});
        canonical_it = inserted_it;
        if(!canon_inserted){
            // This file was already loaded using the canonical path
            Module* existing = canonical_it->second;
            loaded_modules[path] = existing;
            return std::make_pair(Success, existing);
        }
    }

    std::stringstream buffer;
    buffer << in.rdbuf();

    std::string src = buffer.str();
    src.erase( std::remove(src.begin(), src.end(), '\r'), src.end() );

    if(!Forscape::isValidSerial(src)){
        loaded_modules.erase(path);
        if(followed_symlink) loaded_modules.erase(canonical_path);

        return std::make_pair(FileCorrupted, nullptr);
    }else{
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = canonical_path;

        Module* module = new Module(*model, *this);
        registerModule(module);
        discovered_files.push_back(module);
        loaded_modules[path] = module;
        if(followed_symlink) loaded_modules[canonical_path] = module;

        return std::make_pair(Success, module);
    }
}

}
