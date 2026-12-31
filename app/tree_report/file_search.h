#ifndef FILE_SEARCH_H
#define FILE_SEARCH_H

#include "tree_report_entry.h"

namespace Forscape {
class Module;
class Project;

namespace Typeset {
class Editor;
}
}

class FileSearch : public TreeReportEntry {
private:
    Forscape::Typeset::Editor& editor;
    Forscape::Project& project;
    Forscape::Module& module;
    const std::string keyword;
    const bool keyword_in_title;
    const bool case_sensitive;
    const bool whole_word;

public:
    FileSearch(
        Forscape::Typeset::Editor& editor,
        Forscape::Project& project,
        Forscape::Module& module,
        const std::string& keyword,
        bool keyword_in_title,
        bool case_sensitive,
        bool whole_word);
    void updateHits(bool expand);
    virtual void onActivated() override;
    virtual void populateContextMenu(QMenu& menu) override;
    virtual void goToFile() override;

private:
    void setTitle();
};

#endif  // FILE_SEARCH_H
