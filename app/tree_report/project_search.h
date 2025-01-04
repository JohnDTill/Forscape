#ifndef PROJECT_SEARCH_H
#define PROJECT_SEARCH_H

#include "tree_report_entry.h"

namespace Forscape {
class Project;
}

class ProjectSearch : public TreeReportEntry {
private:
    Forscape::Project& project;
    const std::string keyword;
    const bool case_sensitive;
    const bool whole_word;

public:
    ProjectSearch(
        Forscape::Project& project,
        const std::string& keyword,
        bool case_sensitive,
        bool whole_word);
    void updateSearchHits(bool expand = false);
    virtual void onActivated() override;
    virtual void populateContextMenu(QMenu& menu) override;
};

#endif  // PROJECT_SEARCH_H
