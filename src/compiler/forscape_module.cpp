#include "forscape_module.h"

#include "forscape_code_item_identifier.h"
#include "forscape_code_item_symbol.h"
#include "typeset_model.h"
#include "typeset_text.h"

namespace Forscape {

// Explicit template instantiations for other source files
template Symbol& Module::getCodeElement(CodeItemIndex);
template void Module::createCodeElement<Identifier>(const Typeset::Selection&);

Module::Module(Typeset::Model& source_file_document) noexcept
    : source_file_document(source_file_document) {}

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
}

void Module::resetOnEdit() {
    breakImportLinks();
    data.clear();
    symbols.clear();

    source_file_document.clearCodeModelCaches();
}

void Module::runCompilerLocalStages() {
    // DO THIS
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

template<typename T>
static constexpr size_t word_sizeof() noexcept {
    return sizeof(T)/sizeof(size_t) + (0 != sizeof(T)%sizeof(size_t));
}

template<typename T> void Module::createCodeElement(const Typeset::Selection& sel, CodeItemType type) {
    static_assert(sizeof(T) % sizeof(size_t) == 0);
    const CodeItemIndex index = data.size();
    indices.push_back(index);
    linkDocumentToCodeModelEntry(sel, index);
    data.resize(data.size() + word_sizeof<T>());
    T& ref = *reinterpret_cast<T*>(&data[index]);
    ref.type = type;
    ref.selection = sel;
}

template<typename T> void Module::createCodeElement(const Typeset::Selection& sel) {
    createCodeElement<T>(sel, T::expectedType());
}

void Module::createBasicCodeElement(const Typeset::Selection& sel, CodeItemType type) {
    createCodeElement<CodeItem>(sel, type);
}

template<typename T> T& Module::getCodeElement(CodeItemIndex index) {
    assert(index + word_sizeof<T>() <= data.size());

    T& code_item = *reinterpret_cast<T*>(&data[index]);
    assert((code_item.type == T::expectedType()) || (T::expectedType() == CODE_ITEM_TYPE_NONE));

    return code_item;
}

void Module::linkDocumentToCodeModelEntry(const Typeset::Selection& sel, CodeItemIndex index) const {
    assert(sel.isTextSelection());
    sel.left.text->code_model_cache.addEntry(sel.left.index, sel.right.index, index);
}

}
