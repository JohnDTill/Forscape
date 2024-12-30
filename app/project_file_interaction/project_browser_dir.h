#ifndef PROJECT_BROWSER_DIR_H
#define PROJECT_BROWSER_DIR_H

#include "project_browser_item.h"

class ProjectBrowserDirectory : public ProjectBrowserItem {
public:
    virtual ProjectBrowserItemType type() const noexcept override { return ProjectBrowserItemType_Directory; }
    virtual QString getTypeStr() const noexcept override { return "directory"; };
    ProjectBrowserDirectory(QTreeWidgetItem* parent, const std::filesystem::path& path);
    ProjectBrowserDirectory(const std::filesystem::path& path);
    virtual bool isFile() const noexcept override;
    virtual bool isOnDisk() const noexcept override;
    virtual bool isRemoveable() const noexcept override;
    virtual const std::filesystem::path& getPath() const noexcept override;
    virtual void showInExplorer() const noexcept override;
    virtual void respondToTooltip(const QPoint& point) const override;
    QString getQPath() const;
    bool deleteFile() noexcept;

private:
    std::filesystem::path path;

private:
    void onConstruction();
    void updateTextFromFile();
};

#endif  // PROJECT_BROWSER_DIR_H
