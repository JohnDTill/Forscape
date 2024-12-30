#include "project_browser_file.h"

#include "forscape_module.h"
#include "typeset_model.h"
#include "typeset_tooltip.h"
#include <qt_compatability.h>
#include <QDesktopServices>
#include <QDir>
#include <QProcess>
#include <QUrl>

#ifndef NDEBUG
#include <iostream>
#endif

ProjectBrowserFile::ProjectBrowserFile(QTreeWidgetItem* parent, Forscape::Module& module)
    : ProjectBrowserItem(parent), module(module) {
    onConstruction();
}

ProjectBrowserFile::ProjectBrowserFile(Forscape::Module& module)
    : ProjectBrowserItem(), module(module) {
    onConstruction();
}

Forscape::Typeset::Model* ProjectBrowserFile::getModel() const noexcept {
    return &module.source_file_document;
}

bool ProjectBrowserFile::isFile() const noexcept {
    return true;
}

bool ProjectBrowserFile::isOnDisk() const noexcept {
    return !getPath().empty();
}

bool ProjectBrowserFile::isRemoveable() const noexcept {
    return !module.isProjectEntryPoint();
}

const std::filesystem::path& ProjectBrowserFile::getPath() const noexcept {
    return module.source_file_document.path;
}

void ProjectBrowserFile::showInExplorer() const noexcept {
    assert(isOnDisk());
    const auto path = QDir::toNativeSeparators(getQPath());

    // First try to open the directory with the file highlighted
    #ifdef Q_OS_LINUX
    const bool running = QProcess::startDetached("nautilus", {"--select", path});
    #elif def(Q_OS_WIN)
    const bool running = QProcess::startDetached("explorer.exe", {"/select", path}});
    #else
    const bool running = false;
    #endif

    // Give up an open the directory without selecting the file
    if(!running) QDesktopServices::openUrl(path);
}

void ProjectBrowserFile::respondToTooltip(const QPoint& point) const {
    Forscape::Typeset::Tooltip::showText(
        point, getPath(), treeWidget(), treeWidget()->visualItemRect(this), module.docstring);
    // DO THIS
}

QString ProjectBrowserFile::getQPath() const {
    return toQString(getPath());
}

void ProjectBrowserFile::updateTextFromFile(bool indicate_save) {
    const std::filesystem::path& path = getPath();
    const bool unsaved_changes = indicate_save && module.hasUnsavedChanges();
    const QString save_indication = unsaved_changes ? "*" : "";
    const QString title = path.empty() ? "untitled" : toQString(path.filename());
    // DO THIS: change colour?
    // if(unsaved_changes) setForeground(0, ...);
    setText(0, save_indication + title);
}

void ProjectBrowserFile::onConstruction() {
    setIcon(0, module.isProjectEntryPoint() ? QIcon(":/fonts/anchor.svg") : QIcon(":/fonts/pi_file.svg"));
    updateTextFromFile(false);
}

void ProjectBrowserFile::updateTooltip() {
    QString tooltip;

    // DO THIS: this needs to use a typeset tooltip, so that any formatted maths will display

    if(isOnDisk()) tooltip += getQPath();
    if(!module.docstring.empty()){
        if(!tooltip.isEmpty()) tooltip += '\n';
        tooltip += toQString(module.docstring);
    }

    if(!tooltip.isEmpty()) setToolTip(0, tooltip);
}
