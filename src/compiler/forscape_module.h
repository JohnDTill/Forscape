#ifndef FORSCAPE_MODULE_H
#define FORSCAPE_MODULE_H

#include "forscape_common.h"
#include "00_scanner.h"
#include "01_parser.h"
#include "02_symbol_lexical_resolver.h"

namespace Forscape {

struct Symbol;
class Project;

class Module {
private:
    std::vector<size_t> data;
    std::vector<CodeItemIndex> indices;
    std::vector<CodeItemIndex> errors;

    // This is a giant staging area for child arguments
    std::vector<CodeItemIndex> args;

    bool identified_dependent = false;
    FORSCAPE_UNORDERED_SET<Module*> imported_by;
    FORSCAPE_UNORDERED_SET<Module*> imports;

    // Symbol table
    std::vector<CodeItemIndex> symbols;

    Typeset::Model& source_file_document;
    Project& project;

    CodeItemIndex parse_tree_root;

public:
    Module(Typeset::Model& source_file_document, Project& project) noexcept;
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

    // Make sure a file is in the project
    void import(const Typeset::Selection& sel);

    void createSelectionlessCodeElement(CodeItemType type);
    template<typename T> T& createCodeElement(CodeItemType type);
    template<typename T> T& createCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> T& createCodeElement(const Typeset::Selection& sel);
    void createBasicCodeElement(const Typeset::Selection& sel, CodeItemType type);
    void createConstructCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> T& getCodeElement(CodeItemIndex index);
    template<typename T> const T& getCodeElementConst(CodeItemIndex index) const;
    void linkDocumentToCodeModelEntry(const Typeset::Selection& sel, CodeItemIndex index) const;
    void createQuotedError(const Typeset::Selection& sel, ScannerErrorCode code);
    void createError(const Typeset::Marker& marker, ScannerErrorCode code);
    CodeItemType getType(CodeItemIndex index) const noexcept;
    const Typeset::Selection& getSelection(CodeItemIndex index) const noexcept;
    Typeset::Selection makeSelection(CodeItemIndex left, CodeItemIndex right) const noexcept;

    friend Project;
    friend Symbol;

    Scanner scanner; friend Scanner;
    Parser parser; friend Parser;
    SymbolLexicalResolver symbol_lexical_resolver; friend SymbolLexicalResolver;
};

}

#endif  // FORSCAPE_MODULE_H
