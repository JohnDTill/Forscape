#include "project_browser_layout.h"

#include "forscape_module.h"
#include "project_browser_dir.h"
#include "project_browser_file.h"
#include "qt_compatability.h"
#include <QTreeWidget>

#ifndef NDEBUG
#include <iostream>
#endif

ProjectBrowserLayout::ProjectBrowserLayout(QTreeWidget& browser) noexcept
    : widget(browser) {}

ProjectBrowserFile* ProjectBrowserLayout::getFile(const Forscape::Module& module) const noexcept {
    assert(source_files.find(&module) != source_files.end());
    return source_files.find(&module)->second;
}

void ProjectBrowserLayout::reset(const std::vector<Forscape::Module*>& modules) {
    directories.clear();
    source_files.clear();
    widget.clear();

    QTreeWidgetItem* root = widget.invisibleRootItem();
    Forscape::Module& first_module = *modules.back();
    const std::filesystem::path root_path = first_module.path().parent_path();
    root->setData(0, Qt::UserRole, toQString(root_path));
    directories[root_path].root = root;

    // Hide a universal root entry, so the user has the illusion of multiple "top-level" entries
    widget.setRootIsDecorated(false);

    add(modules);
}

void ProjectBrowserLayout::add(const std::vector<Forscape::Module*>& modules) {
    for(Forscape::Module* module : modules) linkToAncestorWithDiscovery(*module);
    sortItems();
}

void ProjectBrowserLayout::indicateSaveState() const {
    for(auto& entry : source_files) entry.second->updateTextFromFile(true);
}

void ProjectBrowserLayout::remove(const Forscape::Module& module) {
    source_files.erase(&module);
}

void ProjectBrowserLayout::removeDirectory(const std::filesystem::path& directory){
    directories.erase(directory);
}

void ProjectBrowserLayout::updateRootPath(const std::filesystem::path& path) {
    if(path == getRootPath()) return;

    const std::filesystem::path old_root_path = getRootPath();
    InvisibleRoot* root = widget.invisibleRootItem();
    root->setData(0, Qt::UserRole, toQString(path));
    assert(directories.find(path) == directories.end());
    directories[path].root = root;

    TreeEntry& old_root_entry = directories.find(old_root_path)->second;
    old_root_entry.dir = new ProjectBrowserDirectory(old_root_path);
    old_root_entry.dir->addChildren(root->takeChildren());
    linkToExistingAncestor(old_root_entry.dir, old_root_path);

    // Effectively adding padding for expand/collapse arrows
    widget.setRootIsDecorated(true);
}

std::filesystem::path ProjectBrowserLayout::getRootPath() const noexcept {
    assert(!isSpanningMultipleDrives());
    const QString& q_str = widget.invisibleRootItem()->data(0, Qt::UserRole).toString();
    return toCppPath(q_str);
}

void ProjectBrowserLayout::setSpanningMultipleDrives() {
    const std::filesystem::path old_root_path = getRootPath();
    InvisibleRoot* root = widget.invisibleRootItem();
    root->setData(0, Qt::UserRole, (const char*)nullptr);

    TreeEntry& old_root_entry = directories.find(old_root_path)->second;
    old_root_entry.dir = new ProjectBrowserDirectory(old_root_path);
    old_root_entry.dir->addChildren(root->takeChildren());
    linkToExistingAncestor(old_root_entry.dir, old_root_path);

    // Effectively adding padding for expand/collapse arrows
    widget.setRootIsDecorated(true);
}

bool ProjectBrowserLayout::isSpanningMultipleDrives() const noexcept {
    return widget.invisibleRootItem()->data(0, Qt::UserRole).constData() == nullptr;
}

static std::filesystem::path getCommonAncestor(const std::filesystem::path& A, const std::filesystem::path& B) {
    const auto A_str = Forscape::pathToUtf8(A);
    const auto B_str = Forscape::pathToUtf8(B);

    size_t differing_index = 0;
    while(differing_index < std::min(A_str.size(), B_str.size())){
        if(A_str[differing_index] != B_str[differing_index]) break;
        else differing_index++;
    }

    return std::filesystem::weakly_canonical(Forscape::utf8ToPath(std::string_view(A_str.data(), differing_index)));
}

void ProjectBrowserLayout::discoverAncestry(const std::filesystem::path& dir_path) {
    const std::filesystem::path root = getRootPath();

    // Find common ancestor of root directory and folder
    if(isSpanningMultipleDrives()){
        // The file will be traced all the way to it's drive. No parent discovery is necessary.
    }else if(root.root_name() != dir_path.root_name()){
        // There is not a common root since the source files span multiple drives. All files will
        // trace back to their drives, which hang off the invisible root.
        setSpanningMultipleDrives();
    }else{
        // New root must be the common parent of the old root and the module directory
        updateRootPath(getCommonAncestor(root, dir_path));
    }
}

void ProjectBrowserLayout::linkToAncestorWithDiscovery(Forscape::Module& module) {
    auto [it, was_inserted] = source_files.insert({&module, nullptr});
    if(!was_inserted) return;  // Already present
    ProjectBrowserFile* entry = new ProjectBrowserFile(module);
    it->second = entry;

    if(entry->isOnDisk()){
        discoverAncestry(module.path().parent_path());
        linkToExistingAncestor(entry, module.path());
    }else{
        widget.invisibleRootItem()->addChild(entry);
    }
}

void ProjectBrowserLayout::linkToExistingAncestor(
        ProjectBrowserItem* orphan_item, const std::filesystem::path& item_path) {
    std::filesystem::path orphan_parent_path = item_path.parent_path();
    auto [it, was_inserted] = directories.insert({orphan_parent_path, TreeEntry{nullptr}});

    // Add missing intermediate directories between the item and the root
    while(was_inserted){
        ProjectBrowserDirectory*& directories_entry = it->second.dir;
        directories_entry = new ProjectBrowserDirectory(orphan_parent_path);
        directories_entry->addChild(orphan_item);
        orphan_item = directories_entry;
        const bool at_drive = (orphan_parent_path.parent_path() == orphan_parent_path);
        orphan_parent_path = orphan_parent_path.parent_path();

        if(at_drive){
            // Drive was just inserted as new entry. No further traversal, link to root and exit.
            assert(isSpanningMultipleDrives());
            widget.invisibleRootItem()->addChild(orphan_item);
            return;
        }

        std::tie(it, was_inserted) = directories.insert({orphan_parent_path, TreeEntry{nullptr}});
    }

    // Finally, we found an existing entry between the item and the root (possibly the root)
    QTreeWidgetItem* preexisting_ancestor = it->second.either;
    preexisting_ancestor->addChild(orphan_item);
}

void ProjectBrowserLayout::sortItems() {
    for(auto& entry : source_files) entry.second->updateTextFromFile(false);
    widget.sortItems(0, Qt::SortOrder::AscendingOrder);
    indicateSaveState();
}
