#include "project_browser.h"

#include "forscape_common.h"
#include "mainwindow.h"
#include "project_browser_file.h"
#include "project_browser_item.h"
#include "qt_compatability.h"
#include "typeset_tooltip.h"
#include <QClipboard>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>

#ifndef NDEBUG
#include <iostream>
#include <QDebug>
#endif

#include <QToolTip>

ProjectBrowser::ProjectBrowser(QWidget* parent, Forscape::Project& project, MainWindow& main_window)
    : QTreeWidget(parent), layout(*this), project(project), main_window(main_window) {
    setHeaderHidden(true);
    setIndentation(10);
    setMinimumWidth(120);
    setContextMenuPolicy(Qt::CustomContextMenu); // Needed to enable context menu
    setSelectionMode(SelectionMode::ExtendedSelection);
    setFont(QFontDatabase::font("JuliaMono", "Regular", 10));

    connect(this, SIGNAL(itemActivated(QTreeWidgetItem*,int)),
            this, SLOT(onItemActivated(QTreeWidgetItem*,int)));
    connect(this, SIGNAL(customContextMenuRequested(QPoint)),
            this, SLOT(onCustomContextMenuRequested(QPoint)));

    connect(action_create_file, SIGNAL(triggered(bool)), &main_window, SLOT(on_actionNew_triggered()));
    action_create_file->setToolTip(tr("Create a new file for the project"));
    connect(action_hide_project_browser, SIGNAL(triggered(bool)), &main_window, SLOT(hideProjectBrowser()));
    action_hide_project_browser->setToolTip(tr("Remove the project browser from view"));
    connect(action_open_selected_file, SIGNAL(triggered(bool)), this, SLOT(onActionOpenFile()));
    connect(action_expand_collapse_dir, SIGNAL(triggered(bool)), this, SLOT(onActionExpandCollapseDir()));
    connect(action_show_in_explorer, SIGNAL(triggered(bool)), this, SLOT(onActionShowInExplorer()));
    connect(action_delete, SIGNAL(triggered(bool)), this, SLOT(onActionDelete()));
    connect(action_rename, SIGNAL(triggered(bool)), this, SLOT(onActionRename()));
    connect(action_copy_name, SIGNAL(triggered(bool)), this, SLOT(onActionCopyName()));
    connect(action_copy_full_path, SIGNAL(triggered(bool)), this, SLOT(onActionCopyFullPath()));

    // DO THIS: whatever drag-and-drop you want to support
    setDragEnabled(true);
    viewport()->setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDropMode::InternalMove);
}

void ProjectBrowser::openProject(const std::vector<Forscape::Module*>& modules) {
    layout.reset(modules);
    currently_viewed = nullptr;
}

void ProjectBrowser::addFiles(const std::vector<Forscape::Module*>& modules) {
    layout.add(modules);
}

void ProjectBrowser::setCurrentlyViewed(const Forscape::Module& module) {
    //Remove highlighting on the old item
    if(currently_viewed) currently_viewed->setFont(0, QFont());

    ProjectBrowserFile* entry = layout.getFile(module);
    entry->setFont(0, QFontDatabase::font("JuliaMono", "Bold", 10));
    currently_viewed = entry;
}

void ProjectBrowser::updateAppearance() {
    layout.indicateSaveState();
    setCurrentlyViewed(main_window.viewedModule());
}

void ProjectBrowser::onItemActivated(QTreeWidgetItem* item, int) {
    assert(item != nullptr);
    ProjectBrowserItem* entry = Forscape::debug_cast<ProjectBrowserItem*>(item);
    if(entry->type() != ProjectBrowserItemType_File) return;
    main_window.viewModel(entry->getModel());
}

void ProjectBrowser::onCustomContextMenuRequested(const QPoint& point) {
    QList<QTreeWidgetItem*> selected = selectedItems();

    QMenu menu(this);
    menu.setToolTipsVisible(true);

    QTreeWidgetItem* item = itemAt(point);

    if(item == nullptr){
        menu.addAction(action_create_file);
        menu.addAction(action_hide_project_browser);
        menu.exec(mapToGlobal(point));
        return;
    }

    const bool clicked_on_selection = (selected.size() > 1) && selected.contains(item);
    if(!clicked_on_selection){
        selected = {item};
        setCurrentItem(item);
    }
    const bool single_selection = (selected.size() == 1);

    bool enable_delete = true;
    for(QTreeWidgetItem* item : selected){
        const ProjectBrowserItem* entry = Forscape::debug_cast<ProjectBrowserItem*>(item);
        enable_delete &= entry->isRemoveable();
    }

    const ProjectBrowserItem* entry = Forscape::debug_cast<ProjectBrowserItem*>(item);
    const QString type = clicked_on_selection ? "selected" : entry->getTypeStr();

    #define ADD(action, enable, tooltip_start, tooltip_end) \
    if(enable) { \
        menu.addAction(action); \
        action->setToolTip(tooltip_start " " + type + " " tooltip_end); \
    }

    ADD(action_open_selected_file, single_selection&&entry->isFile(), "Open the selected", "in the editor");
    if(single_selection && !entry->isFile()){
        action_expand_collapse_dir->setText(entry->isExpanded() ? tr("Collapse") : tr("Expand"));
        menu.addAction(action_expand_collapse_dir);
    }
    ADD(action_show_in_explorer, single_selection&&entry->isOnDisk(), "Show", "in the OS file browser");
    ADD(action_delete, true, "Erase", "from the project and filesystem");
    action_delete->setEnabled(enable_delete);
    if(!enable_delete) action_delete->setToolTip("Project entry point cannot be deleted");
    ADD(action_rename, single_selection, "Rename", "");
    menu.addSeparator();
    ADD(action_copy_name, single_selection, "Copy the", "name to the clipboard");
    ADD(action_copy_full_path, single_selection&&entry->isOnDisk(), "Copy the full", "path to the clipboard");

    menu.exec(mapToGlobal(point));
}

void ProjectBrowser::onActionOpenFile() {
    onItemActivated(currentItem(), 0);
}

void ProjectBrowser::onActionExpandCollapseDir() {
    ProjectBrowserItem* item = currentItem();
    item->setExpanded(!item->isExpanded());
}

void ProjectBrowser::onActionShowInExplorer() {
    currentItem()->showInExplorer();
}

void ProjectBrowser::onActionDelete() {
    // DO THIS: remove from the project and reparse the project
    // files_in_filesystem.erase(item.path);
    // files_in_memory.erase(item.model);
    // main_window.removeFile(item.model);
    currentItem()->deleteInFilesystem();
    // main_window->reparse();
}

void ProjectBrowser::onActionRename() {
    ProjectBrowserItem* item = currentItem();
    const QString type_str = item->getTypeStr();
    const QString old_name = currentItem()->text(0);

    QInputDialog dialog(this);
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    dialog.setWindowTitle(tr("Rename ") + type_str + " \"" + old_name + '"');
    dialog.setLabelText(tr("New name:"));
    dialog.setInputMode(QInputDialog::TextInput);
    if(dialog.exec() != QDialog::Accepted) return;

    const QString text = dialog.textValue();
    const std::filesystem::path old_path = item->getPath();
    std::filesystem::path new_path = old_path;
    new_path.replace_filename(toCppString(text));
    new_path.replace_extension(old_path.extension());
    std::error_code rename_error;
    std::filesystem::rename(old_path, new_path, rename_error);

    if(rename_error){
        QMessageBox messageBox;
        messageBox.critical(nullptr, tr("Error"), tr("Failed to rename ") + type_str + '"' + old_name + '"');
        messageBox.setFixedSize(500,200);
        return;
    }

    item->setText(0, text);
    // DO THIS: all the updates for layout, model.path variables, project, source file import statements, reparse
    //entry.path = new_path;

    //PROJECT BROWSER UPDATE: update paths in the code
}

void ProjectBrowser::onActionCopyName() {
    QGuiApplication::clipboard()->setText(currentItem()->text(0));
}

void ProjectBrowser::onActionCopyFullPath() {
    QGuiApplication::clipboard()->setText(toQString(currentItem()->getPath()));
}

bool ProjectBrowser::event(QEvent* ev) {
    if (ev->type() == QEvent::ToolTip) {
        QHelpEvent *helpEvent = static_cast<QHelpEvent*>(ev);
        if(QTreeWidgetItem* element = itemAt(helpEvent->pos())) {
            const ProjectBrowserItem* entry = Forscape::debug_cast<ProjectBrowserItem*>(element);
            entry->respondToTooltip(helpEvent->pos());
        }else{
            Forscape::Typeset::Tooltip::hideText();
            ev->ignore();
        }

        return true;
    }
    return QTreeWidget::event(ev);
}

void ProjectBrowser::focusOutEvent(QFocusEvent* event) {
    QTreeWidget::focusOutEvent(event);
    if(event->reason() != Qt::FocusReason::PopupFocusReason)
        clearSelection();
}

ProjectBrowserItem* ProjectBrowser::currentItem() const {
    return Forscape::debug_cast<ProjectBrowserItem*>(QTreeWidget::currentItem());
}
