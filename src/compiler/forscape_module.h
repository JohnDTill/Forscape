#ifndef FORSCAPE_MODULE_H
#define FORSCAPE_MODULE_H

#include "forscape_common.h"
#include "forscape_error.h"
#include "forscape_settings.h"
#include "forscape_thread_shared_resources.h"
#include "forscape_token.h"
#include "00_scanner.h"
#include "01_parser.h"
#include "02_03_symbol_lexical_resolver.h"
#include <optional>

class QMenu;

namespace Forscape {

struct Symbol;
class Project;

class DotGenerator;

class Module {
public:
    Typeset::Model& source_file_document;
    std::string docstring;

private:
    // Module
    bool identified_dependent = false;
    FORSCAPE_UNORDERED_SET<Module*> imported_by;
    FORSCAPE_UNORDERED_SET<Module*> imports;

    Project& project;

    // Scanner
    std::vector<Token> tokens;

    // Errors
    std::vector<Error> errors;
    std::vector<Error> warnings;
    std::optional<Error> runtime_error;

    // Id: allow mapping module+symbol to a location without a dictionary lookup in arbitarily many runtimes
    size_t module_id = NONE;

public:
    Module(Typeset::Model& source_file_document, Project& project) noexcept;
    const std::filesystem::path& path() const noexcept;
    bool isProjectEntryPoint() const noexcept;
    bool hasUnsavedChanges() const noexcept;
    Project& getProject() const noexcept;

    // EVENTUALLY: provide access to code model
    void populateContextMenu(QMenu& menu, size_t index);
    void populateHighlightWords(std::vector<Typeset::Selection>& highlighted, const Typeset::Marker& marker);
    void populateGroupings(
        const Typeset::Marker& marker,
        std::vector<Typeset::Selection>& groupings,
        std::vector<Typeset::Construct*>& construct_groupings);
    void resolveTooltip(QPoint pt, size_t index, Typeset::Editor* w);
    void resolveTooltipSymbol(QPoint pt, size_t index, Typeset::Editor* w, const QRect& bounds);
    void resolveTooltipSymbol(QPoint pt, const Symbol* sym, ParseNode pn, Typeset::Editor* w, const QRect& bounds);
    void findUsages(const Typeset::Marker& marker) const noexcept;
    bool findUsages(size_t index) const noexcept;
    void followSymbol(const Typeset::Marker& marker) const noexcept;
    bool followSymbol(size_t index) const noexcept;
    void renameIdentifier(const Typeset::Marker& marker) const noexcept;
    bool renameIdentifier(size_t index) const noexcept;
    AutocompleteCategory getAutocompletePool(
        std::vector<std::string>& candidate_pool,
        const Typeset::Marker& marker,
        const Typeset::Selection& search_phrase,
        bool allow_no_hint);
    void getGlobalVariables(std::vector<std::string>& candidate_pool);
    void getAutocompletePaths(std::vector<std::string>& candidate_pool, Typeset::Selection search_phrase);
    size_t getNumSpacesForNewline(const Typeset::Marker& marker) const noexcept;
    const std::vector<Error>& getErrors() const noexcept;
    const std::vector<Error>& getWarnings() const noexcept;
    const ModuleError* getModuleErrors() const noexcept;
    const ModuleError* getModuleWarnings() const noexcept;
    const Error* getRuntimeError() const noexcept;
    void setRuntimeError(const Error& err);
    void clearRuntimeError() noexcept;
    const std::vector<Token>& getTokens() const noexcept { return tokens; }
    const Code::ParseTree& getParseTree() const noexcept { return parseTree(); }
    const Symbol& fileSymbol() const noexcept;
    std::filesystem::path autocompleteDir() const;

    void showDot();

private:
    void populateHighlightWords(std::vector<Typeset::Selection>& highlighted, size_t index);
    void populateGroupings(
        size_t index,
        bool cursor_is_left,
        std::vector<Typeset::Selection>& groupings,
        std::vector<Typeset::Construct*>& construct_groupings);
    size_t tokenIndex(const Typeset::Marker& marker) const noexcept;
    size_t tokenIndexToLeft(const Typeset::Marker& marker) const noexcept;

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

    void snapshotImportsToSharedResources();
    void applyDeferredFormats();

    // Use the "imports" list to remove this module from other modules' "imported_by" list
    // This is done prior to scanning.
    void breakImportLinks();

    // Make sure a file is in the project
    Module* import(const Typeset::Selection& sel);

    // Create an access point on the selected text to a token
    void linkTextToToken(const Typeset::Selection& sel) const;

    // Create an access point on the selected construct to a token
    void linkConstructToToken(const Typeset::Selection& sel);

    // Patch the doc map of a scripted parse node, where several tokens are treated
    // as a unified identifier
    void fixSubIdDocMap(ParseNode pn);
    void updateSubIdToken(size_t token_index, ParseNode pn, const Typeset::Selection& sel) noexcept;

    // Lift source text to reference-counted memory
    void liftSource(ParseNode pn);
    void liftSourcePhrase(ParseNode pn);
    size_t getNumLiftedPhrases() const noexcept;

    // Report an error
    void error(const Typeset::Selection& sel, Code::ErrorCode code);
    void error(const Typeset::Marker& marker, Code::ErrorCode code);
    void warn(const Typeset::Selection& sel, Code::ErrorCode code);

    // Report a compiler warning
    void dispatchCompilerWarning(const Selection& sel, SettingId id, Code::ErrorCode code);
    void dispatchCompilerWarning(const Error& error, SettingId id);

    void shadowError(const Typeset::Selection& outer, const Typeset::Selection& inner);

    // Register a comma separated numbera number literal
    void registerCommaSeparatedNumber(const Typeset::Selection& sel);

    const Symbol* getSymbol(size_t index) const noexcept;

    friend Project;
    friend Symbol;

    friend DotGenerator;

    RefCountedModuleSharedResources shared_resources;

    Scanner scanner; friend Scanner;
    Parser parser; friend Parser;
    SymbolLexicalResolver symbol_lexical_resolver; friend SymbolLexicalResolver;

    Code::ParseTree& parseTree() noexcept;
    const Code::ParseTree& parseTree() const noexcept;
    Code::SymbolTable& symTable() noexcept;
    const Code::SymbolTable& symTable() const noexcept;
    std::vector<Symbol*>& symbols() noexcept;
    const std::vector<Symbol*>& symbols() const noexcept;
    Module* getModule(size_t module_id) const noexcept;
};

}

#endif  // FORSCAPE_MODULE_H
