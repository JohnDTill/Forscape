#include "search_hit.h"

#include "forscape_module.h"
#include "tree_report_widget.h"
#include "typeset_construct.h"
#include "typeset_label.h"
#include "typeset_line.h"
#include "typeset_selection.h"
#include "typeset_subphrase.h"
#include <qt_compatability.h>

#include <QApplication>
#include <QMenu>

SearchHit::SearchHit(
    QTreeWidgetItem* parent,
    Forscape::Typeset::Editor& editor,
    Forscape::Project& project,
    Forscape::Module& module,
    const Forscape::Typeset::Selection& sel)
        : editor(editor), project(project), module(module) {
    parent->addChild(this);
    line_index = sel.left.getLine()->id;
    Forscape::Typeset::Phrase* p = sel.left.phrase();
    text_index = sel.left.index;
    while(!p->isLine()){
        Forscape::Typeset::Construct* c = p->asSubphrase()->parent;
        text_index = c->prev()->getString().size();
        p = c->parent;
    }
    phrase_index = p->id;

    label = new Forscape::Typeset::Label();
    label->setFontSize(8.0);
    label->appendLink(*sel.getStartLine(), editor, module);
    label->appendSerial(p->toString());
    label->updateWithoutSignal();
    //label->setMinimumSize(0.8*label->size());
    label->setMinimumHeight(label->height());
    label->setMinimumWidth(treeWidget()->width());

    treeWidget()->setItemWidget(this, 0, label);

    setFlags(Qt::NoItemFlags);
}

void SearchHit::onActivated() {
    // Do nothing
}

void SearchHit::populateContextMenu(QMenu& menu) {
    QAction* action_show_in_editor = menu.addAction("Show in editor");
    TreeReportWidget* reporter = dynamic_cast<TreeReportWidget*>(treeWidget());
    reporter->connect(action_show_in_editor, SIGNAL(triggered(bool)),
                      reporter, SLOT(onGoToFile()));
    menu.addSeparator();
    label->populateContextMenu(menu);

    // Just because selecting this item doesn't work.
    reporter->clearSelection();
    QApplication::processEvents();
}

void SearchHit::goToFile() {
    dynamic_cast<TreeReportWidget*>(treeWidget())->emitViewRequest(module, line_index);
}

bool SearchHit::operator<(const QTreeWidgetItem& other) const {
    return line_index < reinterpret_cast<const SearchHit&>(other).line_index;
}
