#ifndef FORSCAPE_PROJECT_H
#define FORSCAPE_PROJECT_H

#include "forscape_common.h"
#include "forscape_module.h"
#include "forscape_program_data.h"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <thread>
#include <readerwriterqueue/readerwriterqueue.h>
#undef TRUE
#undef FALSE
#include <QAction>

namespace Forscape {

class Linker;
class BytecodeGenerator;

enum ImportResult {
    Success,
    FileNotFound,
    FileCorrupted,
};

class Project : public QObject {
    Q_OBJECT

private:
    // EVENTUALLY: what changes if you support multiple projects?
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

    Module* project_entry_point = nullptr;

    std::chrono::time_point<std::chrono::steady_clock> parse_time;

    std::shared_ptr<std::atomic<size_t>> parse_counter = std::make_shared<std::atomic<size_t>>(0);

    std::shared_ptr<ProgramData> program_data;
    std::shared_ptr<ProgramData> active_run_data;

public:
    Project();
    ~Project();
    void clear() noexcept;
    bool hasTimePassedSinceParse(double t) const noexcept;
    const std::vector<Module*>& openProject(Typeset::Model& entry_file);
    void addFiles(const std::vector<Typeset::Model*>& files);
    Module& addFileNotOnDisk(Typeset::Model& model);
    void processSavedModel(Typeset::Model* model);
    void reparse(const std::vector<Module*>& edited_modules);
    bool run();
    void stop() noexcept;
    void removeModules(const std::vector<Module*>& removed_modules);
    const std::vector<Module*>& getDiscoveredFiles() const noexcept;
    void clearDiscoveredFileList() noexcept;
    bool isEntryPoint(const Module* module) const noexcept;
    const Module& entryPoint() const noexcept;
    bool hasEntryPoint() const noexcept;
    Module* getModule(const std::filesystem::path& path) const noexcept;
    Module* getModule(const Typeset::Model* model) const noexcept;
    Module* getModule(size_t module_id) const noexcept;
    bool doesModuleExist(Module* module) const noexcept;
    const FORSCAPE_UNORDERED_SET<Module*>& allModules() const noexcept;
    void rename(const std::filesystem::path& before, const std::filesystem::path& after);
    void respondToDeletion(const std::vector<Module*>& deleted_modules);
    bool getThreadMessage(Message& msg_out) noexcept;
    const std::vector<CallFrame>& getStackTrace() const noexcept;

    void showDot();

    // EVENTUALLY: handle overwrite by replacing source without changing Model*/Module*, reparsing

private:
    void registerModule(Module* module) noexcept;
    std::vector<Module*> identifyDependentModules(const std::vector<Module*>& edited_modules) const;
    std::pair<ImportResult, Module*> getImport(
            const std::filesystem::path& callee_path, std::string_view import_str);
    friend Module;

signals:
    void filenameChange(Forscape::Module&);
};

}

#endif // FORSCAPE_PROJECT_H
