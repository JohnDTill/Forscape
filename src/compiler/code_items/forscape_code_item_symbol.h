#ifndef FORSCAPE_CODE_ITEM_SYMBOL_H
#define FORSCAPE_CODE_ITEM_SYMBOL_H

#include "forscape_code_item.h"

#include "forscape_common.h"

namespace Forscape {

struct Symbol : public CodeItem {
    #ifndef NDEBUG
    static CodeItemType expectedType() noexcept { return CODE_ITEM_TYPE_SYMBOL; }
    #endif

    // This is used for symbol resolution. It generally points to the document source string,
    // but for scripted identifiers it points to an allocated string in an std::list<std::string>.
    std::string_view str_view;

    // The occurences act as a singly-linked list, with each entry point to the tail (this).
    CodeItemIndex last_occurence;

    // The contexts act as a single-linked list. The list will be traversed to find appropriate
    // info based on the scope's active context.
    CodeItemIndex last_invocation_context_info;

    // This is only used if the symbol is a generic function
    // The contexts act as a single-linked list. Selecting a context from this list is used
    // to decide which context info is displayed. The context chosen here should be consistent
    // with the context of the parent scope, and any child scopes.
    CodeItemIndex last_invocation_context;
    CodeItemIndex active_invocation_context;

    // Double-linked list for project usages, external to the local file
    Module* prev_module = nullptr;
    CodeItemIndex prev_module_index;
    Module* next_module = nullptr;
    CodeItemIndex next_module_index;

    void respondToFileAffectedByEdit() noexcept;

private:
    void invalidateLink() noexcept;
    void invalidateRuntimeData() noexcept;

    // The comment comes from the original definition, including resolving aliases.
    // This could be from a different source file.
    // DocumentSelection comment;

    STANDARD_PADDING
};

}

#endif
