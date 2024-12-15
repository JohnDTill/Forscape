#ifndef PROJECT_BROWSER_H
#define PROJECT_BROWSER_H

#include <QTreeWidget>

class ProjectBrowserItem;
namespace Forscape {
class Project;
}

class ProjectBrowser : public QTreeWidget {
    Q_OBJECT

private:
    Forscape::Project& project;

public:
    ProjectBrowser(QWidget* parent, Forscape::Project& project);

private slots:
    void onItemActivated(QTreeWidgetItem* item, int column);
    void onCustomContextMenuRequested(const QPoint& point);
    void onShowSelectedItemInExplorer();

private:
    QAction* create_file = new QAction(tr("Add new file"), this);
    QAction* hide_project_browser = new QAction(tr("Hide project browser"), this);
    QAction* show_in_explorer = new QAction(tr("Show in explorer"), this);
    QAction* open_file = new QAction(tr("Open file"), this);
    QAction* action_rename = new QAction(tr("Rename"), this);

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
