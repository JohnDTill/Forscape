#include "forscape_module.h"

#include "forscape_code_item_filepath.h"
#include "forscape_code_item_identifier.h"
#include "forscape_code_item_symbol.h"
#include "forscape_project.h"
#include "typeset_construct.h"
#include "typeset_model.h"
#include "typeset_text.h"

namespace Forscape {

// Explicit template instantiations for other source files
template Symbol& Module::getCodeElement(CodeItemIndex);
template CodeItemNary& Module::getCodeElement(CodeItemIndex);
template Identifier& Module::createCodeElement<Identifier>(const Typeset::Selection&);
template CodeItemNary& Module::createCodeElement<CodeItemNary>(CodeItemType);
template CodeItemNary& Module::createCodeElement<CodeItemNary>(const Typeset::Selection&, CodeItemType);
template LexicalError& Module::createCodeElement<LexicalError>(const Typeset::Selection&);

Module::Module(Typeset::Model& source_file_document, Project& project) noexcept
    : source_file_document(source_file_document),
      project(project),
      scanner(*this),
      parser(*this),
      symbol_lexical_resolver(*this) {}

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
    breakImportLinks();
    data.clear();
    indices.clear();
    errors.clear();
    args.clear();
    symbols.clear();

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
    for(CodeItemIndex index : symbols){
        Symbol& sym = getCodeElement<Symbol>(index);
        sym.respondToFileAffectedByEdit();
    }
}

void Module::import(const Typeset::Selection& sel) {
    std::string_view path = sel.strView();
    if(path.empty()){
        createError(sel.left, ExpectedModulePath);
        return;
    }

    auto [result, module] = project.getImport(source_file_document.path.root_directory(), path);
    switch (result) {
        case Success:
            module->imported_by.insert(this);
            imports.insert(module);
            createCodeElement<Filepath>(sel).module = module;
            break;
        case FileNotFound:
            createQuotedError(sel, ModuleNotFound);
            break;
        case FileCorrupted:
            // EVENTUALLY: this is deep into edge case handling, but context interaction to
            // open the directory or open the file in a text editor would be nice.
            createQuotedError(sel, CorruptedFile);
            break;
        default: assert(false);
    }

}

void Module::createSelectionlessCodeElement(CodeItemType type) {
    indices.push_back(data.size());
    data.push_back(type);
}

template<typename T>
static constexpr size_t word_sizeof() noexcept {
    return sizeof(T)/sizeof(size_t) + (0 != sizeof(T)%sizeof(size_t));
}

template<typename T> T& Module::createCodeElement(CodeItemType type) {
    const CodeItemIndex index = data.size();
    indices.push_back(index);
    data.resize(data.size() + word_sizeof<T>());
    T& ref = *reinterpret_cast<T*>(&data[index]);
    ref.type = type;

    return ref;
}

template<typename T> T& Module::createCodeElement(const Typeset::Selection& sel, CodeItemType type) {
    const CodeItemIndex index = data.size();
    indices.push_back(index);
    linkDocumentToCodeModelEntry(sel, index);
    data.resize(data.size() + word_sizeof<T>());
    T& ref = *reinterpret_cast<T*>(&data[index]);
    ref.type = type;
    ref.selection = sel;

    return ref;
}

template<typename T> T& Module::createCodeElement(const Typeset::Selection& sel) {
    return createCodeElement<T>(sel, T::expectedType());
}

void Module::createBasicCodeElement(const Typeset::Selection& sel, CodeItemType type) {
    createCodeElement<CodeItem>(sel, type);
}

void Module::createConstructCodeElement(const Typeset::Selection& sel, CodeItemType type) {
    const CodeItemIndex index = data.size();
    indices.push_back(index);
    linkDocumentToCodeModelEntry(sel, index);
    data.resize(data.size() + word_sizeof<ConstructCodeItem>());
    ConstructCodeItem& ref = *reinterpret_cast<ConstructCodeItem*>(&data[index]);
    ref.type = type;
    ref.selection = sel;
    ref.construct = sel.left.text->nextConstructAsserted();
    ref.construct->code_model_cache.index = index;
}

template<typename T> T& Module::getCodeElement(CodeItemIndex index) {
    assert(index + word_sizeof<T>() <= data.size());

    T& code_item = *reinterpret_cast<T*>(&data[index]);
    assert((code_item.type == T::expectedType()) || (T::expectedType() == CODE_ITEM_TYPE_NONE));

    return code_item;
}

template<typename T> const T& Module::getCodeElementConst(CodeItemIndex index) const {
    assert(index + word_sizeof<T>() <= data.size());

    const T& code_item = *reinterpret_cast<const T*>(&data[index]);
    assert((code_item.type == T::expectedType()) || (T::expectedType() == CODE_ITEM_TYPE_NONE));

    return code_item;
}

void Module::linkDocumentToCodeModelEntry(const Typeset::Selection& sel, CodeItemIndex index) const {
    assert(sel.isTextSelection());
    sel.left.text->code_model_cache.addEntry(sel.left.index, sel.right.index, index);
}

void Module::createQuotedError(const Typeset::Selection& sel, ScannerErrorCode code) {
    errors.push_back(data.size());
    ScannerError& error = createCodeElement<ScannerError>(sel);
    error.code = code;
}

void Module::createError(const Typeset::Marker& marker, ScannerErrorCode code) {
    createQuotedError(Typeset::Selection(marker, marker), code);
}

CodeItemType Module::getType(CodeItemIndex index) const noexcept {
    return getCodeElementConst<CodeItem>(index).type;
}

const Typeset::Selection& Module::getSelection(CodeItemIndex index) const noexcept {
    return getCodeElementConst<CodeItem>(index).selection;
}

Typeset::Selection Module::makeSelection(CodeItemIndex left, CodeItemIndex right) const noexcept {
    return Typeset::Selection(getSelection(left).left, getSelection(right).right);
}

}
