#include "project_browser_item.h"

ProjectBrowserItem::ProjectBrowserItem(QTreeWidgetItem* parent) : QTreeWidgetItem(parent){}

ProjectBrowserItem::ProjectBrowserItem() : QTreeWidgetItem(){}

Forscape::Typeset::Model* ProjectBrowserItem::getModel() const noexcept { return nullptr; }

Forscape::Module* ProjectBrowserItem::getModule() const noexcept { return nullptr; }

void ProjectBrowserItem::deleteInFilesystem() {
    if(isOnDisk()) std::filesystem::remove(getPath());
    delete this;
}
