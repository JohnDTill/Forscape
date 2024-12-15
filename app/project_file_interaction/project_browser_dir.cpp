#include "project_browser_dir.h"

#include <qt_compatability.h>
#include <QDir>
#include <QFileIconProvider>
#include <QProcess>

ProjectBrowserDirectory::ProjectBrowserDirectory(QTreeWidgetItem* parent, const std::filesystem::path& path)
    : ProjectBrowserItem(parent), path(path) {
    onConstruction();
}

ProjectBrowserDirectory::ProjectBrowserDirectory(const std::filesystem::path& path)
    : ProjectBrowserItem(), path(path) {
    onConstruction();
}

void ProjectBrowserDirectory::showInExplorer() const noexcept {
    QStringList args;
    args << QDir::toNativeSeparators(toQString(path));
    QProcess::execute("explorer.exe", args);
}

void ProjectBrowserDirectory::onConstruction() {
    setExpanded(true);
    setIcon(0, QFileIconProvider().icon(QFileIconProvider::Folder));
    setText(0, toQString(path.filename()));
    setToolTip(0, toQString(path));
}
