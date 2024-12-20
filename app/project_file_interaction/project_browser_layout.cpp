#include "project_browser_layout.h"

#include "forscape_module.h"
#include "project_browser_dir.h"
#include "project_browser_file.h"
#include <QTreeWidget>

void ProjectBrowserLayout::reset(Forscape::Module& main_file) {
    directories.clear();
    widget.clear();

    setRootPath(main_file.path().parent_path());
    new ProjectBrowserFile(widget.invisibleRootItem(), main_file);
}

void ProjectBrowserLayout::add(const std::vector<Forscape::Module*> modules) {

}

void ProjectBrowserLayout::setRootPath(const std::filesystem::path& path) {
    QTreeWidgetItem* root = widget.invisibleRootItem();
    directories[path].root = root;
    root->setData(0, Qt::UserRole, path.c_str());
}

const char* ProjectBrowserLayout::getRootPath() const noexcept {
    return reinterpret_cast<const char*>(widget.invisibleRootItem()->data(0, Qt::UserRole).constData());
}

static bool hasParent(const std::filesystem::path& child_candidate, const std::filesystem::path& parent_candidate){
    const auto child_str = child_candidate.u8string();
    const auto parent_str = parent_candidate.u8string();
    const auto differing_index = parent_str.compare(child_str);

    return differing_index == static_cast<int>(parent_str.size());
}

void ProjectBrowserLayout::linkToAncestor(Forscape::Module& module) {
    std::filesystem::path dir = module.path().parent_path();
    std::filesystem::path root = getRootPath();

    auto module_entry = new ProjectBrowserFile(module);

    // Link the file to it's parent folder
    auto result = directories.find(dir);
    if(result != directories.end()){
        // The parent directory is already in the project - link it and return
        TreeEntry preexisting_folder_entry = result->second;
        preexisting_folder_entry.either->addChild(module_entry);
        return;
    }

    // Since the parent directory is not in the project, we need to discover the new common parent

    //
    QList<QTreeWidgetItem*> children_taken_from_invisible_root;

    // Find common ancestor of root directory and folder
    if(isSpanningMultipleDrives()){
        // The file will be traced all the way to it's drive. No parent discovery is necessary.
    }else if(root.root_name() != dir.root_name()){
        // These files come from different drives; change root to nothing since no common ancestor
        children_taken_from_invisible_root = widget.invisibleRootItem()->takeChildren();
    }else if(!hasParent(dir, root)){
        // New root must be the common parent of the old root and the module directory
        std::filesystem::path new_root = root.parent_path();
        while(new_root.u8string().size() > uncommon_index){
            assert(new_root.has_parent_path());
            new_root = new_root.parent_path();
        }

        children_taken_from_invisible_root = widget.invisibleRootItem()->takeChildren();
        directories.erase(root);
        setRootPath(new_root);
    }

    linkItemToExistingAncestor(module_entry, dir);

    if(!children_taken_from_invisible_root.empty()){
        linkItemToExistingAncestor(children_taken_from_invisible_root.back(), stale_root_path / "fake");
        children_taken_from_invisible_root.pop_back();
        QTreeWidgetItem* entry_for_stale_root = files_in_filesystem[stale_root_path];
        entry_for_stale_root->addChildren(children_taken_from_invisible_root);
    }
}

void ProjectBrowserLayout::linkItemToExistingAncestor(
        ProjectBrowserItem* orphan_item, const std::filesystem::path& item_path) {
    std::filesystem::path path = item_path.parent_path();
    auto [it, was_inserted] = directories.insert({path, TreeEntry{nullptr}});

    // Add missing intermediate directories between the item and the root
    while(was_inserted){
        widget.setRootIsDecorated(true); //Effectively adding padding for expand/collapse arrows

        ProjectBrowserDirectory*& directories_entry = it->second.dir;
        directories_entry = new ProjectBrowserDirectory(path);
        directories_entry->addChild(orphan_item);
        orphan_item = directories_entry;

        const bool at_drive = (path.parent_path() == path);
        if(at_drive){
            widget.invisibleRootItem()->addChild(orphan_item);
            // TODO: what was this doing? Does the folder name need modification?
            // item->setText(0, toQString(*path.begin()));
            return;
        }

        path = path.parent_path();
        std::tie(it, was_inserted) = directories.insert({path, TreeEntry{nullptr}});
    }

    // Finally, we found an existing entry between the item and the root (possibly the root)
    QTreeWidgetItem* preexisting_ancestor = it->second.either;
    preexisting_ancestor->addChild(orphan_item);
}
