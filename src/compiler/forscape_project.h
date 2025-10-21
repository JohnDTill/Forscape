#ifndef FORSCAPE_PROJECT_H
#define FORSCAPE_PROJECT_H

#include "forscape_common.h"
#include "forscape_module.h"
#include <chrono>
#include <filesystem>
#include <thread>
#include <readerwriterqueue/readerwriterqueue.h>
#include <QAction>

#include "05_global_static_eval.h"

#include "ast_template.h"

namespace Forscape {

namespace Ast {
    class Value;
}

enum ImportResult {
    Success,
    FileNotFound,
    FileCorrupted,
};

struct SymbolInstance {
    const Ast::Value* value;
    Ast::Type* lowest_type;
    Ast::Type* highest_type;
    size_t last_instance_id = NONE;
};

// Since the threads are designed to be safe with no synchronisation, the module resources
// must be read-only. The program must do some bookkeeping for which modules it has used.
struct ModuleRuntimeInfo {
    ModuleSharedResources* rsc;
    bool is_init = false;
    size_t symbol_offset;
};

struct SymbolRuntimeInfo {
    const Ast::Value* value;
};

struct ProgramData {
    moodycamel::ReaderWriterQueue<Message> msg_queue;

    std::vector<ModuleRuntimeInfo> module_runtime_info;
    std::vector<size_t> symbol_to_runtime_info_map;
    std::vector<SymbolRuntimeInfo> symbol_runtime_info;

    std::vector<const Ast::Value*> stack;
    const Ast::Value* ret_val;

    Ast::Stmt* ast_root = nullptr;

    SymbolRuntimeInfo& getSymbolInfo(size_t module_id, size_t symbol_id) noexcept {
        const size_t global_index = module_runtime_info[module_id].symbol_offset + symbol_id;
        const size_t unique_index = symbol_to_runtime_info_map[global_index];
        assert(unique_index < symbol_runtime_info.size());

        return symbol_runtime_info[unique_index];
    }
};

class Project : public QObject {
    Q_OBJECT

private:
    // DO THIS: what changes if you support multiple projects?
    // - The module wraps a model, so that is okay to have two modules pointing to one model
    // - The model => token mapping does not support this... except it is okay
    //   - The scan/parse/lexical-resolve stages should only happen once. Same with wider lexical resolution.
    // - Loading models would propably use singleton
    //   - Global map of path => model, local map of model => module?

    // To resolve imports. Files are added here, and once in memory they are only removed
    // if they are deleted from within the IDE.
    FORSCAPE_UNORDERED_MAP<std::filesystem::path, Module*> loaded_modules;
    FORSCAPE_UNORDERED_MAP<Typeset::Model*, Module*> modules_not_on_disk;

    // A dependent list used for easy access - should be consistent with the above
    FORSCAPE_UNORDERED_SET<Module*> all_modules;
    std::vector<Module*> modules_list;

    // A list of files found while following the project entry point imports, to be
    // shown in the IDE file browser.
    std::vector<Module*> discovered_files;

    Module* project_entry_point;

    std::chrono::time_point<std::chrono::steady_clock> parse_time;

    size_t parse_counter = 0;

    std::shared_ptr<ProgramData> program_data;

public:
    void clear() noexcept;
    bool hasTimePassedSinceParse(double t) const noexcept;
    const std::vector<Module*>& openProject(Typeset::Model& entry_file);
    void addFiles(const std::vector<Typeset::Model*>& files);
    Module& addFileNotOnDisk(Typeset::Model& model);
    void processSavedModel(Typeset::Model* model);
    void reparse(const std::vector<Module*>& edited_modules);
    void run();
    void removeModules(const std::vector<Module*>& removed_modules);
    const std::vector<Module*>& getDiscoveredFiles() const noexcept;
    void clearDiscoveredFileList() noexcept;
    bool isEntryPoint(const Module* module) const noexcept;
    const Module& entryPoint() const noexcept;
    bool hasEntryPoint() const noexcept;
    Module* getModule(const std::filesystem::path& path) const noexcept;
    Module* getModule(const Typeset::Model* model) const noexcept;
    Module* getModule(size_t module_id) noexcept;
    bool doesModuleExist(Module* module) const noexcept;
    const FORSCAPE_UNORDERED_SET<Module*>& allModules() const noexcept;
    void rename(const std::filesystem::path& before, const std::filesystem::path& after);
    void respondToDeletion(const std::vector<Module*>& deleted_modules);
    bool getThreadMessage(Message& msg_out) noexcept;

    // DO THIS: handle overwrite by replacing source without changing Model*/Module*, reparsing

private:
    void registerModule(Module* module) noexcept;
    std::vector<Module*> identifyDependentModules(const std::vector<Module*>& edited_modules) const;
    std::pair<ImportResult, Module*> getImport(
            const std::filesystem::path& callee_path, std::string_view import_str);
    friend Module;

    void mapModuleDataToProgramData();

signals:
    void filenameChange(Forscape::Module&);
};

}

#endif // FORSCAPE_PROJECT_H
