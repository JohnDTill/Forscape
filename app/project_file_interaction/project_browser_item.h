#ifndef PROJECT_BROWSER_ITEM_H
#define PROJECT_BROWSER_ITEM_H

#include <QTreeWidgetItem>
#include <filesystem>

namespace Forscape {
    class Module;
    namespace Typeset {
        class Model;
    }
}

enum ProjectBrowserItemType {
    ProjectBrowserItemType_File,
    ProjectBrowserItemType_Directory,
};

class ProjectBrowserItem : public QTreeWidgetItem {
public:
    ProjectBrowserItem(QTreeWidgetItem* parent);
    ProjectBrowserItem();
    virtual ProjectBrowserItemType type() const noexcept = 0;
    virtual QString getTypeStr() const noexcept = 0;
    virtual bool isFile() const noexcept = 0;
    virtual bool isOnDisk() const noexcept = 0;
    virtual bool isRemoveable() const noexcept = 0;
    virtual const std::filesystem::path& getPath() const noexcept = 0;
    virtual Forscape::Typeset::Model* getModel() const noexcept;
    virtual Forscape::Module* getModule() const noexcept;
    virtual void showInExplorer() const noexcept = 0;
    virtual void respondToTooltip(const QPoint& point) const = 0;
    void deleteInFilesystem();
};

#endif  // PROJECT_BROWSER_ITEM_H
