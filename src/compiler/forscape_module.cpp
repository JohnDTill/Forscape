#include "forscape_module.h"

#include "code_error_types.h"
#include "forscape_code_model.h"
#include "forscape_project.h"
#include "forscape_symbol.h"
#include "typeset_construct.h"
#include "typeset_editor.h"
#include "typeset_model.h"
#include "typeset_text.h"
#include "typeset_tooltip.h"

namespace Forscape {

Module::Module(Typeset::Model& source_file_document, Project& project) noexcept
    : source_file_document(source_file_document),
      project(project),
      scanner(*this),
      parser(*this),
      symbol_lexical_resolver(*this) {}

const std::filesystem::path& Module::path() const noexcept {
    return source_file_document.path;
}

bool Module::isProjectEntryPoint() const noexcept {
    return project.isEntryPoint(this);
}

bool Module::hasUnsavedChanges() const noexcept {
    return !source_file_document.isSavedDeepComparison();
}

void Module::populateContextMenu(QMenu& menu, size_t index) {
    assert(index != NONE);

    const auto& token = tokens[index];

    switch(token.type){
        case TokenTypes::FILEPATH:
            CodeAction::setupGoToFile(menu, *reinterpret_cast<Module*>(token.flag));
            break;
        default: break;
    }
}

void Module::populateHighlightWords(std::vector<Typeset::Selection>& highlighted, const Typeset::Marker& marker) {
    const auto indices = marker.cacheIndices();
    populateHighlightWords(highlighted, indices.second);
    if(highlighted.empty()) populateHighlightWords(highlighted, indices.first);
}

void Module::resolveTooptip(QPoint pt, size_t index, Typeset::Editor* w) {
    if(index != NONE){
        const auto& token = tokens[index];
        switch(token.type){
            case TokenTypes::FILEPATH:{
                Module& module = *reinterpret_cast<Module*>(token.flag);
                const double xL = w->xScreen(token.sel.left.x());
                const double xR = w->xScreen(token.sel.right.x());
                const double yT = w->yScreen(token.sel.yTop());
                const double yB = w->yScreen(token.sel.yBot());
                const QRect bounds(xL, yT, xR-xL, yB-yT);
                const std::string title = module.path().empty() ? "Not saved" : module.path();
                Typeset::Tooltip::showText(pt, title, w, bounds, module.docstring);
                return;
            }

            case TokenTypes::IDENTIFIER: {
                const double xL = w->xScreen(token.sel.left.x());
                const double xR = w->xScreen(token.sel.right.x());
                const double yT = w->yScreen(token.sel.yTop());
                const double yB = w->yScreen(token.sel.yBot());
                const QRect bounds(xL, yT, xR-xL, yB-yT);
                // DO THIS: what gets shown here?
                Typeset::Tooltip::showText(pt, token.sel.str(), w, bounds);

                const ParseNode pn = token.flag;
                assert(pn != NONE);
                const size_t symbol_index = parser.parse_tree.getFlag(pn);
                if(symbol_index == NONE) return;
                const Symbol& symbol = symbol_lexical_resolver.symbol_table.symbols[symbol_index];
                for(size_t usage_index = symbol.last_usage_index; usage_index != NONE;){
                    const Code::SymbolUsage& usage = symbol_lexical_resolver.symbol_table.symbol_usages[usage_index];
                    w->hovered_words.push_back(usage.sel);
                    usage_index = usage.prev_usage_index;
                }
                w->update();
                return;
            }

            default: break;
        }
    }

    Forscape::Typeset::Tooltip::hideText();
}

void Module::followSymbol(const Typeset::Marker& marker) {
    const auto indices = marker.cacheIndices();
    if(followSymbol(indices.second)) return;
    followSymbol(indices.first);
}

bool Module::followSymbol(size_t index) {
    if(index == NONE) return false;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::FILEPATH:
            CodeAction::goToFile(*reinterpret_cast<Module*>(token.flag));
            return true;

        default: break;
    }

    return false;
}

const std::vector<Error>& Module::getErrors() const noexcept {
    return errors;
}

void Module::populateHighlightWords(std::vector<Typeset::Selection>& highlighted, size_t index) {
    if(index == NONE) return;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::FILEPATH:
            highlighted.push_back(token.sel);
            break;

        case TokenTypes::IDENTIFIER: {
            const ParseNode pn = token.flag;
            assert(pn != NONE);
            const size_t symbol_index = parser.parse_tree.getFlag(pn);
            if(symbol_index == NONE) return;
            const Symbol& symbol = symbol_lexical_resolver.symbol_table.symbols[symbol_index];
            for(size_t usage_index = symbol.last_usage_index; usage_index != NONE;){
                const Code::SymbolUsage& usage = symbol_lexical_resolver.symbol_table.symbol_usages[usage_index];
                highlighted.push_back(usage.sel);
                usage_index = usage.prev_usage_index;
            }
            break;
        }

        default: break;
    }
}

size_t Module::tokenIndex(const Typeset::Marker& marker) const noexcept {
    const auto& cache = marker.text->code_model_cache.entries;
    for(const auto& entry : cache)
        if(entry.text_end >= marker.index) return NONE;
        else if(entry.text_start >= marker.index) return entry.index;
    return NONE;
}

void Module::discoverDependentModules(std::vector<Module*>& dependentModules) {
    if(identified_dependent) return;
    identified_dependent = true;
    dependentModules.push_back(this);
    for(Module* module : imported_by) module->discoverDependentModules(dependentModules);
}

void Module::resetDependencyCache() {
    identified_dependent = false;
}

void Module::resetOnAffected() {
    removeSymbolUsagesFromOtherModules();
    // DO THIS: remove relevant whole-project symbol resolution errors
}

void Module::resetOnEdit() {
    docstring.clear();
    breakImportLinks();
    tokens.clear();
    symbols.clear();
    errors.clear();

    source_file_document.clearCodeModelCaches();
}

void Module::runCompilerLocalStages() {
    scanner.scan();
    parser.parse();
    symbol_lexical_resolver.resolve();
}

void Module::runExternalReferenceResolution() {
    // DO THIS
}

void Module::breakImportLinks() {
    for(Module* imported_module : imports) imported_module->imported_by.erase(this);
    imports.clear();
}

void Module::removeSymbolUsagesFromOtherModules() {
    for(Symbol& sym : symbols)
        sym.respondToFileAffectedByEdit();
}

Module* Module::import(const Typeset::Selection& sel) {
    std::string_view path = sel.strView();

    if(path.empty()){
        error(sel.left, Code::EXPECTED_FILEPATH);
        return nullptr;
    }

    auto [result, module] = project.getImport(source_file_document.path.parent_path(), path);
    switch (result) {
        case Success:
            module->imported_by.insert(this);
            imports.insert(module);
            return module;
        case FileNotFound:
            error(sel, Code::FILE_NOT_FOUND);
            return nullptr;
        case FileCorrupted:
            // EVENTUALLY: this is deep into edge case handling, but context interaction to
            // open the directory or open the file in a text editor would be nice.
            error(sel, Code::FILE_CORRUPTED);
            return nullptr;
        default: assert(false); return nullptr;
    }
}

void Module::linkTextToToken(const Typeset::Selection& sel) const {
    assert(!sel.isEmpty());

    const size_t token_index = tokens.size();

    if(sel.isTextSelection()){
        sel.left.text->code_model_cache.addEntry(sel.left.index, sel.right.index, token_index);
    }else{
        assert(sel.isPhraseSelection());

        sel.left.text->code_model_cache.addEntry(sel.left.index, sel.left.text->getString().size(), token_index);
        sel.left.text->nextConstructAsserted()->code_model_cache.index = token_index;
        sel.right.text->code_model_cache.addEntry(0, sel.right.index, token_index);

        for(Typeset::Text* t = sel.left.text->nextTextAsserted(); t != sel.right.text; t = t->nextTextAsserted()){
            t->code_model_cache.addEntry(0, t->getString().size(), token_index);
            t->nextConstructAsserted()->code_model_cache.index = token_index;
        }
    }
}

void Module::linkConstructToToken(const Typeset::Selection& sel) {
    Typeset::Construct* con = sel.left.text->nextConstructAsserted();
    con->code_model_cache.index = tokens.size() - 1;
    tokens.back().flag = reinterpret_cast<size_t>(con);
}

void Module::error(const Typeset::Selection& sel, Code::ErrorCode code) {
    errors.push_back(Error(sel, code));
}

void Module::error(const Typeset::Marker& marker, Code::ErrorCode code) {
    error(Typeset::Selection(marker, marker), code);
}

void Module::registerCommaSeparatedNumber(const Typeset::Selection& sel) {
    source_file_document.registerCommaSeparatedNumber(sel);
}

}
