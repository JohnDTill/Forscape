#ifndef TREE_REPORT_ENTRY_H
#define TREE_REPORT_ENTRY_H

#include <QTreeWidgetItem>

class TreeReportEntry : public QTreeWidgetItem {
public:
    virtual void onActivated() = 0;
    virtual void populateContextMenu(QMenu& menu) = 0;
    virtual void goToFile() {}
};

#endif  // TREE_REPORT_ENTRY_H
