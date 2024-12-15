#ifndef PROJECT_BROWSER_ITEM_H
#define PROJECT_BROWSER_ITEM_H

#include <QTreeWidgetItem>
#include <filesystem>

namespace Forscape {
    class Module;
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
    virtual void showInExplorer() const noexcept = 0;
};

#endif  // PROJECT_BROWSER_ITEM_H
