#include "project_browser_file.h"

#include "forscape_module.h"
#include "typeset_model.h"
#include <qt_compatability.h>
#include <QDir>
#include <QProcess>

ProjectBrowserFile::ProjectBrowserFile(QTreeWidgetItem* parent, Forscape::Module& module)
    : ProjectBrowserItem(parent), module(module) {
    onConstruction();
}

ProjectBrowserFile::ProjectBrowserFile(Forscape::Module& module)
    : ProjectBrowserItem(), module(module) {
    onConstruction();
}

void ProjectBrowserFile::showInExplorer() const noexcept {
    assert(isSavedToDisk());
    QStringList args;
    args << "/select," << QDir::toNativeSeparators(getQPath());
    QProcess::execute("explorer.exe", args);
}

const std::filesystem::path& ProjectBrowserFile::getPath() const noexcept {
    return module.source_file_document.path;
}

QString ProjectBrowserFile::getQPath() const {
    return toQString(getPath());
}

bool ProjectBrowserFile::isSavedToDisk() const noexcept {
    return !getPath().empty();
}

void ProjectBrowserFile::onConstruction() {
    setIcon(0, QIcon(":/fonts/anchor.svg"));
    updateTextFromFile();
}

void ProjectBrowserFile::updateTextFromFile() {
    const std::filesystem::path& path = getPath();
    setText(0, path.empty() ? "untitled" : toQString(path.filename()));
}

void ProjectBrowserFile::updateTooltip() {
    QString tooltip;

    // DO THIS: this needs to use a typeset tooltip, so that any formatted maths will display

    if(isSavedToDisk()) tooltip += getQPath();
    if(!module.docstring.empty()){
        if(!tooltip.isEmpty()) tooltip += '\n';
        tooltip += toQString(module.docstring);
    }

    if(!tooltip.isEmpty()) setToolTip(0, tooltip);
}
