#ifndef FORSCAPE_PROJECT_H
#define FORSCAPE_PROJECT_H

#include "forscape_common.h"
#include "forscape_module.h"
#include <filesystem>

namespace Forscape {

enum ImportResult {
    Success,
    FileNotFound,
    FileCorrupted,
};

class Project {
private:
    // To resolve imports. Files are added here, and once in memory they are only removed
    // if they are deleted from within the IDE.
    FORSCAPE_UNORDERED_MAP<std::filesystem::path, Module*> loaded_modules;

    // A list of files found while following the project entry point imports, to be
    // shown in the IDE file browser.
    std::vector<Typeset::Model*> discovered_files;

    Module* project_entry_point;

public:
    void openProject(Typeset::Model* entry_file);
    void addFiles(std::vector<Typeset::Model*> files);
    void reparse(const std::vector<Module*>& edited_modules);
    void removeModules(const std::vector<Module*>& removed_modules);

private:
    std::vector<Module*> identifyDependentModules(const std::vector<Module*>& edited_modules) const;
    std::pair<ImportResult, Module*> getImport(
            const std::filesystem::path& callee_path, std::string_view import_str);
    friend Module;
};

}

#endif // FORSCAPE_PROJECT_H
