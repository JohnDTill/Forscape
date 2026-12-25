#include "project_browser_dir.h"

#include "typeset_tooltip.h"
#include <qt_compatability.h>
#include <QDesktopServices>
#include <QDir>
#include <QFileIconProvider>
#include <QProcess>
#include <QUrl>

ProjectBrowserDirectory::ProjectBrowserDirectory(QTreeWidgetItem* parent, const std::filesystem::path& path)
    : ProjectBrowserItem(parent), path(path) {
    onConstruction();
}

ProjectBrowserDirectory::ProjectBrowserDirectory(const std::filesystem::path& path)
    : ProjectBrowserItem(), path(path) {
    onConstruction();
}

bool ProjectBrowserDirectory::isFile() const noexcept {
    return false;
}

bool ProjectBrowserDirectory::isOnDisk() const noexcept {
    return true;
}

bool ProjectBrowserDirectory::isRemoveable() const noexcept {
    // EVENTUALLY: this is rather inefficient
    bool removeable = true;
    for(int i = childCount(); i-->0;)
        removeable &= reinterpret_cast<ProjectBrowserItem*>(child(i))->isRemoveable();

    return removeable;
}

const std::filesystem::path& ProjectBrowserDirectory::getPath() const noexcept {
    return path;
}

void ProjectBrowserDirectory::showInExplorer() const noexcept {
    QDesktopServices::openUrl(QDir::toNativeSeparators(toQString(path)));
}

void ProjectBrowserDirectory::respondToTooltip(const QPoint& point) const {
    Forscape::Typeset::Tooltip::showText(
        point, Forscape::pathToUtf8(path), treeWidget(), treeWidget()->visualItemRect(this));
}

void ProjectBrowserDirectory::onConstruction() {
    setExpanded(true);
    setIcon(0, QFileIconProvider().icon(QFileIconProvider::Folder));
    setText(0, toQString(path.filename()));
}
