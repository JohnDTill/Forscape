#ifndef FORSCAPE_CODE_MODEL_H
#define FORSCAPE_CODE_MODEL_H

#include <limits>
#include <string>
#include <unordered_set>
#include <vector>

typedef size_t DocumentIndex;
typedef size_t DocumentSelection;
typedef size_t CodeElementIndex;
typedef size_t Type;
typedef size_t Value;
class Module;

static constexpr size_t NONE = std::numeric_limits<size_t>::max();

struct InvocationContext {
    CodeElementIndex prev_invocation_context;
};

// These are created in an execution thread while the IDE interactions take place in parallel
// in the main GUI thread!
// could use an std::list<SymbolInvocationContextInfo>* to push in a thread safe way
// actually most implementations of std::list would support this, but it isn't specified by the standard,
// so best use a specific list
struct SymbolInvocationContextInfo {
    Type type;
    Value value;
    Value approximate_value;
    CodeElementIndex prev_context_info;
};

struct SymbolModel {
    // This is used for symbol resolution. It generally points to the document source string,
    // but for scripted identifiers it points to an allocated string in an std::list<std::string>.
    std::string_view str_view;

    // The occurences act as a singly-linked list, with each entry point to the tail (this).
    CodeElementIndex last_occurence;

    // The contexts act as a single-linked list. The list will be traversed to find appropriate
    // info based on the scope's active context.
    CodeElementIndex last_invocation_context_info;

    // This is only used if the symbol is a generic function
    // The contexts act as a single-linked list. Selecting a context from this list is used
    // to decide which context info is displayed. The context chosen here should be consistent
    // with the context of the parent scope, and any child scopes.
    CodeElementIndex last_invocation_context;
    CodeElementIndex active_invocation_context;

    // Double-linked list for project usages, external to the local file
    Module* prev_alias_model = nullptr;
    CodeElementIndex prev_alias_index;
    Module* next_alias_model = nullptr;
    CodeElementIndex next_alias_index;

    void invalidateLink() noexcept {
        // Remove from list by attaching adjacent entries
        //if(prev_alias_model) prev_alias_model->setNextAlias(prev_alias_index, next_alias_model, next_alias_index);
        //if(next_alias_model) next_alias_model->setPrevAlias(next_alias_index, prev_alias_model, prev_alias_index);

        // Invalidate links (this is not strictly necessary- it would be a bug to access them before they are set)
        prev_alias_model = nullptr;
        next_alias_model = nullptr;
        prev_alias_index = NONE;
        next_alias_index = NONE;
    }

    void invalidateRuntimeData() noexcept {
        last_invocation_context_info = NONE;
    }

    void respondToFileAffectedByEdit() noexcept {
        invalidateLink();
        invalidateRuntimeData();
    }

    // The comment comes from the original definition, including resolving aliases.
    // This could be from a different source file.
    DocumentSelection comment;
};

struct NaryOperatorModel {
    DocumentSelection selection;
    CodeElementIndex argument_list;
};

class Module {
    std::unordered_set<Module*> imported_by;  // Tracked to update downstream files on edit

    void localFileStages() {
        // scan
        // parse
        // resolve lexical symbols
    }

    void reactToEditsInDependencies() {

    }

    void reactToEdits();

    // The code model should be fully allocated in the early stages, with missing links
    // to info found later in the pipeline.
    // The IDE can use in a read-only fashion, and the compiler/runtime can write to it
    // without any mutex.

    // The recorded results from independent early stages (scan/parse/local-symbol-resolution)
    // should remain valid unless the local file changes. Dependent file changes should not
    // invalidate this information.

    // The document must map to the code model for syntax formatting and interactions
    // The code model must map to the document, and the global project to achieve
    // interactions, e.g. find all or replace all variables.

    // To highlight matching local occurences of a variable under the cursor (or hovered)
    const std::vector<DocumentSelection>& getWordHighlights(DocumentIndex index);
    const std::vector<DocumentSelection>& getGroupingHighlights(DocumentIndex index);

    // This potentially spans files across the project
    const std::vector<DocumentSelection>& getWordOccurencesGlobal(DocumentIndex index);

    // Local variable suggestions
    // Filename / module suggestions
    // Module member suggestions
    // Class member suggestions
    const std::vector<DocumentSelection>& getAutocompleteSuggestions(DocumentIndex index);

    // This uses information from the early scan/parse/local-symbol-resolution phases,
    // then also information from the compile-time-execution phase, symbol-offset phase,
    // and dynamic-execution phase. The available information will expand.
    // This needs to be formatted.
    void getTooltip(DocumentIndex index);
};

#endif  // FORSCAPE_CODE_MODEL_H
