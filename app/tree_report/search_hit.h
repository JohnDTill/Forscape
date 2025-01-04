#ifndef SEARCH_HIT_H
#define SEARCH_HIT_H

#include "tree_report_entry.h"

namespace Forscape {
class Module;
class Project;

namespace Typeset{
class Label;
class Selection;
}
}

class SearchHit : public TreeReportEntry {
private:
    Forscape::Project& project;
    Forscape::Module& module;
    size_t line_index;
    size_t phrase_index;
    size_t text_index;
    Forscape::Typeset::Label* label;

public:
    SearchHit(
        QTreeWidgetItem* parent,
        Forscape::Project& project,
        Forscape::Module& module,
        const Forscape::Typeset::Selection& sel);
    ~SearchHit();
    virtual void onActivated() override;
    virtual void populateContextMenu(QMenu& menu) override;
    virtual void goToFile() override;
};

#endif  // SEARCH_HIT_H
