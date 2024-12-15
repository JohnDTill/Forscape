#ifndef PROJECT_BROWSER_DIR_H
#define PROJECT_BROWSER_DIR_H

#include "project_browser_item.h"

class ProjectBrowserDirectory : public ProjectBrowserItem {
public:
    virtual ProjectBrowserItemType type() const noexcept override { return ProjectBrowserItemType_Directory; }
    ProjectBrowserDirectory(QTreeWidgetItem* parent, const std::filesystem::path& path);
    ProjectBrowserDirectory(const std::filesystem::path& path);
    virtual void showInExplorer() const noexcept override;
    const std::filesystem::path& getPath() const noexcept;
    QString getQPath() const;
    bool deleteFile() noexcept;

private:
    std::filesystem::path path;

private:
    void onConstruction();
    void updateTextFromFile();
};

#endif  // PROJECT_BROWSER_DIR_H
