#ifndef FORSCAPE_CODE_MODEL_H
#define FORSCAPE_CODE_MODEL_H

#include <string>
#include <vector>

typedef size_t DocumentIndex;
typedef size_t DocumentSelection;

// Blocking
    // Single-file
        // Scan (includes file identification)
        // Parse
        // Symbol lexical resolution
    // Module member resolution
        // (Impossible w/ classes because of generic funcs, but modules are global and unconditional)
        // (class members may still be unresolved during interactions...)
// Parallel with IDE interaction
    // Compile time execution
    // Symbol offset calculation
    // Hidden interpretation (?) (have option to continuously interpret)

class CodeModel {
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
