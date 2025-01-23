#ifndef PROJECT_BROWSER_FILE_H
#define PROJECT_BROWSER_FILE_H

#include "project_browser_item.h"

class ProjectBrowserFile : public ProjectBrowserItem {
public:
    virtual ProjectBrowserItemType type() const noexcept override { return ProjectBrowserItemType_File; }
    virtual QString getTypeStr() const noexcept override { return "file"; };
    ProjectBrowserFile(QTreeWidgetItem* parent, Forscape::Module& module);
    ProjectBrowserFile(Forscape::Module& module);
    virtual bool isFile() const noexcept override;
    virtual bool isOnDisk() const noexcept override;
    virtual bool isRemoveable() const noexcept override;
    virtual const std::filesystem::path& getPath() const noexcept override;
    virtual void showInExplorer() const noexcept override;
    virtual void respondToTooltip(const QPoint& point) const override;
    virtual Forscape::Typeset::Model* getModel() const noexcept override;
    virtual Forscape::Module* getModule() const noexcept override;
    QString getQPath() const;
    void updateTextFromFile(bool indicate_save);    

private:
    Forscape::Module& module;

private:
    void onConstruction();
};

#endif  // PROJECT_BROWSER_FILE_H
