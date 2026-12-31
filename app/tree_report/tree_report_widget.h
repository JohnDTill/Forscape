#ifndef TREE_REPORT_WIDGET_H
#define TREE_REPORT_WIDGET_H

#include <QTreeWidget>

namespace Forscape {
class Module;
class Project;

namespace Typeset {
class Editor;
class Model;
class Selection;
}
}

class TreeReportWidget : public QTreeWidget {
    Q_OBJECT

private:
    Forscape::Typeset::Editor& editor;
    Forscape::Project& project;
    QTreeWidgetItem* active = nullptr;

public:
    TreeReportWidget(Forscape::Typeset::Editor& editor, Forscape::Project& project, QWidget* parent = nullptr);
    void search(const std::string& term, bool case_sensitive, bool whole_word);
    void search(Forscape::Module& module, const std::string& term, bool case_sensitive, bool whole_word);
    void reportUsages(
        const std::vector<Forscape::Typeset::Selection>& usages,
        const std::string& usage_term,
        const QString& str);
    void emitViewRequest(Forscape::Module& module, size_t line);

private slots:
    void onItemActivated(QTreeWidgetItem* item, int column);
    void onCustomContextMenuRequested(const QPoint& point);
    void onGoToFile();
    void onDeleteItem();

protected:
    virtual void mouseDoubleClickEvent(QMouseEvent* event) override;

signals:
    void viewRequest(Forscape::Typeset::Model* model, size_t line);
};

#endif  // TREE_REPORT_WIDGET_H
