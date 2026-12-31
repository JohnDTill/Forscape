#include "file_search.h"

#include <forscape_module.h>
#include "search_hit.h"
#include "tree_report_widget.h"
#include "typeset_model.h"
#include <qt_compatability.h>

#include <QMenu>

FileSearch::FileSearch(
    Forscape::Typeset::Editor& editor,
    Forscape::Project& project,
    Forscape::Module& module,
    const std::string& keyword,
    bool keyword_in_title,
    bool case_sensitive,
    bool whole_word)
        : editor(editor),
          project(project),
          module(module),
          keyword(keyword),
          keyword_in_title(keyword_in_title),
          case_sensitive(case_sensitive),
          whole_word(whole_word) {
    setTitle();
    setBackground(0, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
}

void FileSearch::setTitle() {
    QString title;
    if(keyword_in_title) title += "Search for \"" + toQString(keyword) + "\" in ";
    title += toQString(module.path().empty() ? "Untitled" : module.path());
    setText(0, title);
}

void FileSearch::updateHits(bool expand) {
    std::vector<Forscape::Typeset::Selection> hits;
    module.source_file_document.search(keyword, hits, case_sensitive, whole_word);

    for(const auto& sel : hits)
        addChild(new SearchHit(this, editor, project, module, sel));

    if(expand) setExpanded(true);

    switch (childCount()) {
        case 0:
            if(keyword_in_title) setText(0, text(0) + " - no results");
            else delete this;
            break;

        case 1:
            setText(0, text(0) + " - 1 result");
            break;

        default:
            setText(0, text(0) + " - " + QString::number(childCount()) + " results");
            break;
    }
}

void FileSearch::onActivated() {

}

void FileSearch::populateContextMenu(QMenu& menu) {
    QAction* action_show_in_editor = menu.addAction("Show file");
    TreeReportWidget* reporter = dynamic_cast<TreeReportWidget*>(treeWidget());
    reporter->connect(action_show_in_editor, SIGNAL(triggered(bool)),
                      reporter, SLOT(onGoToFile()));

    if(keyword_in_title){
        QAction* action_clear_this = menu.addAction("Clear entry");
        TreeReportWidget* reporter = dynamic_cast<TreeReportWidget*>(treeWidget());
        reporter->connect(action_clear_this, SIGNAL(triggered(bool)),
                          reporter, SLOT(onDeleteItem()));
    }
}

void FileSearch::goToFile() {
    dynamic_cast<TreeReportWidget*>(treeWidget())->emitViewRequest(module, 0);
}
