#ifndef PROJECT_BROWSER_H
#define PROJECT_BROWSER_H

#include <QTreeWidget>

#include "project_browser_layout.h"

class MainWindow;
class ProjectBrowserItem;
namespace Forscape {
class Project;
namespace Typeset {
class Model;
}
}

class ProjectBrowser : public QTreeWidget {
    Q_OBJECT

private:
    ProjectBrowserLayout layout;
    Forscape::Project& project;
    MainWindow& main_window;

    ProjectBrowserFile* currently_viewed = nullptr; // Used to give affordance

public:
    ProjectBrowser(QWidget* parent, Forscape::Project& project, MainWindow& main_window);
    void openProject(const std::vector<Forscape::Module*>& modules);
    void addFiles(const std::vector<Forscape::Module*>& modules);
    void setCurrentlyViewed(const Forscape::Module& module);
    void updateAppearance();

private slots:
    void onItemActivated(QTreeWidgetItem* item, int column);
    void onCustomContextMenuRequested(const QPoint& point);
    void onActionOpenFile();
    void onActionExpandCollapseDir();
    void onActionShowInExplorer();
    void onActionDelete();
    void onActionRename();
    void onActionCopyName();
    void onActionCopyFullPath();

protected:
    virtual bool event(QEvent* ev) override;
    virtual void focusOutEvent(QFocusEvent* event) override;

private:
    QAction* action_create_file = new QAction(tr("Add new file"), this);
    QAction* action_hide_project_browser = new QAction(tr("Hide project browser"), this);
    QAction* action_open_selected_file = new QAction(tr("Open file"), this);
    QAction* action_expand_collapse_dir = new QAction(tr("Expand"), this);
    QAction* action_show_in_explorer = new QAction(tr("Show in explorer"), this);
    QAction* action_delete = new QAction(tr("Delete"), this);
    QAction* action_rename = new QAction(tr("Rename"), this);
    QAction* action_copy_name = new QAction(tr("Copy name"), this);
    QAction* action_copy_full_path = new QAction(tr("Copy full path"), this);

    ProjectBrowserItem* currentItem() const;

    // DO THIS: which of these to use?
    /*
    virtual void dragEnterEvent(QDragEnterEvent* event) override;
    virtual void dragLeaveEvent(QDragLeaveEvent* event) override;
    virtual void dropEvent(QDropEvent* event) override;
    virtual void dragMoveEvent(QDragMoveEvent* event) override;
    virtual QModelIndex moveCursor(QAbstractItemView::CursorAction cursorAction, Qt::KeyboardModifiers modifiers) override;
    */
};

#endif  // PROJECT_BROWSER_H
