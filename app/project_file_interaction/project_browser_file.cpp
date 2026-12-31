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

Forscape::Module* ProjectBrowserFile::getModule() const noexcept {
    return &module;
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
    #elif defined(Q_OS_WIN)
    const bool running = QProcess::startDetached("explorer.exe", {"/select", path});
    #else
    const bool running = false;
    #endif

    // Give up an open the directory without selecting the file
    if(!running) QDesktopServices::openUrl(path);
}

void ProjectBrowserFile::respondToTooltip(const QPoint& point) const {
    const std::string title = isOnDisk() ? Forscape::pathToUtf8(getPath()) : "Not saved";
    Forscape::Typeset::Tooltip::showText(
        point, title, treeWidget(), treeWidget()->visualItemRect(this), module.docstring);
}

QString ProjectBrowserFile::getQPath() const {
    return toQString(getPath());
}

void ProjectBrowserFile::updateTextFromFile(bool indicate_save) {
    const std::filesystem::path& path = getPath();
    const bool unsaved_changes = indicate_save && module.hasUnsavedChanges();
    const QString save_indication = unsaved_changes ? "*" : "";
    const QString title = path.empty() ? "untitled" : toQString(path.filename());
    // EVENTUALLY: change colour?
    // if(unsaved_changes) setForeground(0, ...);
    setText(0, save_indication + title);
}

void ProjectBrowserFile::onConstruction() {
    setIcon(0, module.isProjectEntryPoint() ? QIcon(":/fonts/anchor.svg") : QIcon(":/fonts/pi_file.svg"));
    updateTextFromFile(false);
}
