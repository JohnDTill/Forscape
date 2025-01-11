#include "project_search.h"

#include "file_search.h"
#include "forscape_project.h"
#include "tree_report_widget.h"
#include "typeset_themes.h"
#include <qt_compatability.h>

#include <QMenu>

ProjectSearch::ProjectSearch(
    Forscape::Typeset::Editor& editor,
    Forscape::Project& project,
    const std::string& keyword,
    bool case_sensitive,
    bool whole_word)
        : editor(editor),
          project(project),
          keyword(keyword),
          case_sensitive(case_sensitive),
          whole_word(whole_word) {
    setText(0, "Search for \"" + toQString(keyword) + '"');
    setBackground(0, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
}

void ProjectSearch::updateSearchHits(bool expand) {
    for(Forscape::Module* module : project.allModules()){
        auto file_search = new FileSearch(editor, project, *module, keyword, false, case_sensitive, whole_word);
        addChild(file_search);
        file_search->updateHits(expand);
    }

    switch (childCount()) {
        case 0: setText(0, text(0) + " - no results"); break;
        case 1: setText(0, text(0) + " - 1 file"); break;
        default: setText(0, text(0) + " - " + QString::number(childCount()) + " files"); break;
    }

    if(expand) setExpanded(true);
}

void ProjectSearch::onActivated() {

}

void ProjectSearch::populateContextMenu(QMenu& menu) {
    QAction* action_clear_this = menu.addAction("Clear entry");
    TreeReportWidget* reporter = dynamic_cast<TreeReportWidget*>(treeWidget());
    reporter->connect(action_clear_this, SIGNAL(triggered(bool)),
                      reporter, SLOT(onDeleteItem()));
}
