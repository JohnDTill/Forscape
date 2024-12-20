#ifndef PROJECT_BROWSER_LAYOUT_H
#define PROJECT_BROWSER_LAYOUT_H

#include "forscape_common.h"
#include <filesystem>

class ProjectBrowserDirectory;
class ProjectBrowserItem;
class QTreeWidget;
class QTreeWidgetItem;

// This class constructs a tree of the project files

class ProjectBrowserLayout {
private:
    typedef QTreeWidgetItem InvisibleRoot;
    typedef union { ProjectBrowserDirectory* dir; InvisibleRoot* root; QTreeWidgetItem* either; } TreeEntry;
    FORSCAPE_UNORDERED_MAP<std::filesystem::path, TreeEntry> directories;
    QTreeWidget& widget;

public:
    void reset(Forscape::Module& main_file);
    void add(const std::vector<Forscape::Module*> modules);

private:
    void setRootPath(const std::filesystem::path& path);
    const char* getRootPath() const noexcept;
    bool isSpanningMultipleDrives();
    void linkToAncestor(Forscape::Module& module);
    void linkItemToExistingAncestor(ProjectBrowserItem* orphan_item, const std::filesystem::path& item_path);
};

#endif  // PROJECT_BROWSER_LAYOUT_H
