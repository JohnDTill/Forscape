#ifndef PROJECT_BROWSER_LAYOUT_H
#define PROJECT_BROWSER_LAYOUT_H

#include "forscape_common.h"
#include <filesystem>

class ProjectBrowserDirectory;
class ProjectBrowserFile;
class ProjectBrowserItem;
class QTreeWidget;
class QTreeWidgetItem;

// This class constructs a tree of the project files

class ProjectBrowserLayout {
private:
    typedef QTreeWidgetItem InvisibleRoot;
    typedef union { ProjectBrowserDirectory* dir; InvisibleRoot* root; QTreeWidgetItem* either; } TreeEntry;
    FORSCAPE_UNORDERED_MAP<std::filesystem::path, TreeEntry> directories;
    FORSCAPE_UNORDERED_MAP<Forscape::Module*, ProjectBrowserFile*> source_files;
    QTreeWidget& widget;

public:
    ProjectBrowserLayout(QTreeWidget& browser) noexcept;
    ProjectBrowserFile* getFile(const Forscape::Module& module) const noexcept;
    void reset(const std::vector<Forscape::Module*>& modules);
    void add(const std::vector<Forscape::Module*>& modules);
    void indicateSaveState() const;
    void remove(const Forscape::Module& module);
    void removeDirectory(const std::filesystem::path& directory);

private:
    void updateRootPath(const std::filesystem::path& path);
    std::filesystem::path getRootPath() const noexcept;
    void setSpanningMultipleDrives();
    bool isSpanningMultipleDrives() const noexcept;
    void discoverAncestry(const std::filesystem::path& path);
    void linkToAncestorWithDiscovery(Forscape::Module& module);
    void linkToExistingAncestor(ProjectBrowserItem* orphan_item, const std::filesystem::path& item_path);
    void sortItems();
};

#endif  // PROJECT_BROWSER_LAYOUT_H
