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
    // DO THIS: errors are tricky, since you could have errors during the inter-module linking stage,
    // so there isn't a clear place to call clear.
    // * Scanner errors with link to location
    // * Parser errors with lexical stack trace
    // * Lexical symbol resolution errors with lexical stack trace
    // Sort errors by line before displaying, instead of compiler stages
    // Include warnings

    bool identified_dependent = false;
    FORSCAPE_UNORDERED_SET<Module*> imported_by;
    FORSCAPE_UNORDERED_SET<Module*> imports;

    // Symbol table
    std::vector<CodeItemIndex> symbols;

    Typeset::Model& source_file_document;
    Project& project;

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
    template<typename T> T& createCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> T& createCodeElement(const Typeset::Selection& sel);
    void createBasicCodeElement(const Typeset::Selection& sel, CodeItemType type);
    void createConstructCodeElement(const Typeset::Selection& sel, CodeItemType type);
    template<typename T> T& getCodeElement(CodeItemIndex index);
    void linkDocumentToCodeModelEntry(const Typeset::Selection& sel, CodeItemIndex index) const;
    void createQuotedError(const Typeset::Selection& sel, const std::string_view msg);
    void createError(const Typeset::Marker& marker, const std::string_view msg);

    friend Project;
    friend Symbol;

    Scanner scanner; friend Scanner;
    Parser parser; friend Parser;
    SymbolLexicalResolver symbol_lexical_resolver; friend SymbolLexicalResolver;
};

}

#endif  // FORSCAPE_MODULE_H
