#include "tree_report_widget.h"

#include "file_search.h"
#include "forscape_module.h"
#include "forscape_project.h"
#include "project_search.h"
#include <QFontDatabase>
#include <QMenu>
#include <QMouseEvent>

TreeReportWidget::TreeReportWidget(Forscape::Typeset::Editor& editor, Forscape::Project& project, QWidget* parent)
        : QTreeWidget(parent),
          editor(editor),
          project(project) {
    setHeaderHidden(true);
    setIndentation(15);
    setMinimumWidth(120);
    setContextMenuPolicy(Qt::CustomContextMenu); // Needed to enable context menu
    //setSelectionMode(SelectionMode::NoSelection);
    setFont(QFontDatabase::font("JuliaMono", "Regular", 8));

    connect(this, SIGNAL(itemActivated(QTreeWidgetItem*,int)),
            this, SLOT(onItemActivated(QTreeWidgetItem*,int)));
    connect(this, SIGNAL(customContextMenuRequested(QPoint)),
            this, SLOT(onCustomContextMenuRequested(QPoint)));

    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
}

void TreeReportWidget::search(const std::string& term, bool case_sensitive, bool whole_word) {
    auto project_search = new ProjectSearch(editor, project, term, case_sensitive, whole_word);
    insertTopLevelItem(0, project_search);
    project_search->updateSearchHits(true);
}

void TreeReportWidget::search(
        Forscape::Module& module,
        const std::string& term,
        bool case_sensitive,
        bool whole_word) {
    auto file_search = new FileSearch(editor, project, module, term, true, case_sensitive, whole_word);
    insertTopLevelItem(0, file_search);
    file_search->updateHits(true);
}

void TreeReportWidget::emitViewRequest(Forscape::Module& module, size_t line) {
    if(!project.doesModuleExist(&module)) return;
    emit viewRequest(&module.source_file_document, line);
}

void TreeReportWidget::onItemActivated(QTreeWidgetItem* item, int) {
    dynamic_cast<TreeReportEntry*>(item)->onActivated();
}

void TreeReportWidget::onCustomContextMenuRequested(const QPoint& point) {
    QMenu menu;

    active = itemAt(point);
    if(active){
        dynamic_cast<TreeReportEntry*>(active)->populateContextMenu(menu);
    }

    if(topLevelItemCount() != 0){
        menu.addSeparator();
        QAction* action = menu.addAction("Clear all search results");
        connect(action, SIGNAL(triggered(bool)), this, SLOT(clear()));
    }

    menu.exec(mapToGlobal(point));
}

void TreeReportWidget::onGoToFile() {
    dynamic_cast<TreeReportEntry*>(active)->goToFile();
}

void TreeReportWidget::onDeleteItem() {
    delete active;
}

void TreeReportWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    QTreeWidget::mouseDoubleClickEvent(event);
    emit activated(indexAt(event->pos()));
}
