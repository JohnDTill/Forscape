#include "project_browser.h"

#include "forscape_common.h"
#include "project_browser_item.h"
#include <QFontDatabase>
#include <QMenu>

ProjectBrowser::ProjectBrowser(QWidget* parent, Forscape::Project& project)
    : QTreeWidget(parent), project(project){
    setHeaderHidden(true);
    setIndentation(10);
    setMinimumWidth(120);
    setRootIsDecorated(false); //Hide a universal root entry, so the user has the illusion of multiple "top-level" entries
    setContextMenuPolicy(Qt::CustomContextMenu); //Needed to enable context menu
    setSelectionMode(SelectionMode::ExtendedSelection);
    setFont(QFontDatabase::font("JuliaMono", "Regular", 10));

    connect(this, SIGNAL(itemActivated(QTreeWidgetItem*,int)),
            this, SLOT(onItemActivated(QTreeWidgetItem*,int)));
    connect(this, SIGNAL(customContextMenuRequested(QPoint)),
            this, SLOT(onCustomContextMenuRequested(QPoint)));

    // DO THIS: whatever drag-and-drop you want to support
    setDragEnabled(true);
    viewport()->setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDropMode::InternalMove);
}

void ProjectBrowser::onItemActivated(QTreeWidgetItem* item, int column) {
    // DO THIS
}

void ProjectBrowser::onCustomContextMenuRequested(const QPoint& point) {
    QList<QTreeWidgetItem*> selected = selectedItems();

    QMenu menu(this);
    menu.setToolTipsVisible(true);

    QTreeWidgetItem* item = itemAt(point);
    if(item == nullptr){
        /*
        QAction* new_file = menu.addAction(tr("Add New File"));
        new_file->setToolTip(tr("Create a new file for the project"));
        connect(new_file, SIGNAL(triggered(bool)), main_window, SLOT(on_actionNew_triggered()));

        QAction* hide = menu.addAction(tr("Hide project browser"));
        hide->setToolTip(tr("Remove the project browser from view"));
        connect(hide, SIGNAL(triggered(bool)), main_window, SLOT(hideProjectBrowser()));
        */
    }

    /*else if(itemIsFile(item)){
        //Item is file
        FileEntry* file_item = debug_cast<FileEntry*>(item);
        QAction* open_file = menu.addAction(tr("Open File"));
        open_file->setToolTip(tr("Open the selected file in the editor"));
        connect(open_file, SIGNAL(triggered(bool)), this, SLOT(onFileClicked()));

        if(file_item->isSavedToDisk()){
            QAction* show_in_explorer = menu.addAction(tr("Show in Explorer"));
            show_in_explorer->setToolTip(tr("Show in the OS file browser"));
            connect(show_in_explorer, SIGNAL(triggered(bool)), this, SLOT(onShowInExplorer()));
        }

        auto m = file_item->model;
        if(m != Forscape::Program::instance()->program_entry_point){
            QAction* delete_file = menu.addAction(tr("Delete"));
            delete_file->setToolTip(tr("Erase this file"));
            connect(delete_file, SIGNAL(triggered(bool)), this, SLOT(onDeleteFile()));
        }

        QAction* rename_file = menu.addAction(tr("Rename"));
        rename_file->setToolTip(tr("Change the filename"));
        connect(rename_file, SIGNAL(triggered(bool)), this, SLOT(onFileRenamed()));

        menu.addSeparator();
        QAction* copy_name = menu.addAction(tr("Copy file name"));
        copy_name->setToolTip(tr("Copy the file name to the clipboard"));
        connect(copy_name, SIGNAL(triggered(bool)), this, SLOT(onCopyFileName()));

        if( file_item->isSavedToDisk() ){
            QAction* copy_full_path = menu.addAction(tr("Copy full path"));
            copy_full_path->setToolTip(tr("Copy the full path to the clipboard"));
            connect(copy_full_path, SIGNAL(triggered(bool)), this, SLOT(onCopyFilePath()));
        }
    }else{
        QAction* show_in_explorer = menu.addAction(tr("Show in Explorer"));
        show_in_explorer->setToolTip(tr("Show in the OS file browser"));
        connect(show_in_explorer, SIGNAL(triggered(bool)), this, SLOT(onShowInExplorer()));

        QAction* rename_folder = menu.addAction(tr("Rename"));
        rename_folder->setToolTip(tr("Change the directory name"));
        connect(rename_folder, SIGNAL(triggered(bool)), this, SLOT(onDirectoryRenamed()));

        QAction* expand = menu.addAction(item->isExpanded() ? tr("Collapse") : tr("Expand"));
        connect(expand, SIGNAL(triggered(bool)), this, SLOT(expandDirectory()));

        menu.addSeparator();
        QAction* copy_name = menu.addAction(tr("Copy directory name"));
        copy_name->setToolTip(tr("Copy the directory name to the clipboard"));
        connect(copy_name, SIGNAL(triggered(bool)), this, SLOT(onCopyDirName()));

        QAction* copy_full_path = menu.addAction(tr("Copy full path"));
        copy_full_path->setToolTip(tr("Copy the full path to the clipboard"));
        connect(copy_full_path, SIGNAL(triggered(bool)), this, SLOT(onCopyDirPath()));
    }
    */

    menu.exec(mapToGlobal(point));
}

void ProjectBrowser::onShowSelectedItemInExplorer() {
    currentItem()->showInExplorer();
}

ProjectBrowserItem* ProjectBrowser::currentItem() const {
    return Forscape::debug_cast<ProjectBrowserItem*>(QTreeWidget::currentItem());
}
