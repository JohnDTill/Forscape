#ifndef FORSCAPE_MODULE_H
#define FORSCAPE_MODULE_H

#include "forscape_common.h"

namespace Forscape {

struct Symbol;
class Project;

class Module {
private:
    std::vector<size_t> data;
    std::vector<CodeItemIndex> indices;

    bool identified_dependent = false;
    FORSCAPE_UNORDERED_SET<Module*> imported_by;
    FORSCAPE_UNORDERED_SET<Module*> imports;

    // Symbol table
    std::vector<CodeItemIndex> symbols;

    Typeset::Model& source_file_document;

public:
    Module(Typeset::Model& source_file_document) noexcept;
    // DO THIS: provide access to code model

private:
    // Recursively discover modules which depend on this, allowing for cyclical imports
    void discoverDependentModules(std::vector<Module*>& dependentModules);
    void resetDependencyCache();

    // Prepare affected modules for repeating whole-project steps
    void resetOnAffected();

    // Prepare edited modules for rescanning by resetting their state, including
    // where other unaffected modules recorded usage by edited modules.
    void resetOnEdit();

    // Do the scanner, parser, and lexical symbol resolution steps which do not depend on other modules
    void runCompilerLocalStages();

    // Do module reference resolution
    void runExternalReferenceResolution();

    // Use the "imports" list to remove this module from other modules' "imported_by" list
    // This is done prior to scanning.
    void breakImportLinks();

    // For each symbol referenced here and defined in another module, remove usages.
    void removeSymbolUsagesFromOtherModules();

    template<typename T> void createCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> void createCodeElement(const Typeset::Selection& sel);
    void createBasicCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> T& getCodeElement(CodeItemIndex index);
    void linkDocumentToCodeModelEntry(const Typeset::Selection& sel, CodeItemIndex index) const;

    friend Project;
    friend Symbol;

    class Scanner;
    friend Scanner;
};

}

#endif  // FORSCAPE_MODULE_H
