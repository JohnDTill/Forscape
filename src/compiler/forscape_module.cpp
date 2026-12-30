#include "forscape_module.h"

#include "code_error_types.h"
#include "forscape_code_model.h"
#include "forscape_dot_generator.h"
#include "forscape_project.h"
#include "forscape_symbol.h"
#include "qt_compatability.h"
#include "typeset_construct.h"
#include "typeset_editor.h"
#include "typeset_model.h"
#include "typeset_settings.h"
#include "typeset_text.h"
#include "typeset_tooltip.h"

#include "qgraphvizcall.h"

namespace Forscape {

Module::Module(Typeset::Model& source_file_document, Project& project) noexcept
    : source_file_document(source_file_document),
      project(project),
      scanner(*this),
      parser(*this),
      symbol_lexical_resolver(*this),
      shared_resources(std::make_shared<ModuleSharedResources>()) {
    shared_resources->module = this;
}

const std::filesystem::path& Module::path() const noexcept {
    return source_file_document.path;
}

bool Module::isProjectEntryPoint() const noexcept {
    return project.isEntryPoint(this);
}

bool Module::hasUnsavedChanges() const noexcept {
    return !source_file_document.isSavedDeepComparison();
}

Project& Module::getProject() const noexcept {
    return project;
}

void Module::populateContextMenu(QMenu& menu, size_t index) {
    if(index == NONE){
        CodeAction::setupModuleDotView(menu, *this);
        CodeAction::setupProgramDotView(menu, getProject());
        return;
    }

    const auto& token = tokens[index];

    switch(token.type){
        case TokenTypes::FILEPATH:
            CodeAction::setupGoToFile(menu, *reinterpret_cast<Module*>(token.flag));
            break;
        case TokenTypes::IDENTIFIER:
            if(const Symbol* sym = getSymbol(index)) CodeAction::setupVariable(menu, *sym, project);
            break;
        default: break;
    }
}

void Module::populateHighlightWords(std::vector<Typeset::Selection>& highlighted, const Typeset::Marker& marker) {
    const auto indices = marker.cacheIndices();
    populateHighlightWords(highlighted, indices.second);
    if(highlighted.empty()) populateHighlightWords(highlighted, indices.first);
}

void Module::populateGroupings(
        const Typeset::Marker& marker,
        std::vector<Typeset::Selection>& groupings,
        std::vector<Typeset::Construct*>& construct_groupings) {
    const auto indices = marker.cacheIndices();
    populateGroupings(indices.first, false, groupings, construct_groupings);
    populateGroupings(indices.second, true, groupings, construct_groupings);
}

void Module::resolveTooltip(QPoint pt, size_t index, Typeset::Editor* w) {
    if(index != NONE){
        const auto& token = tokens[index];
        const double xL = w->xScreen(token.sel.left.x());
        const double xR = w->xScreen(token.sel.right.x());
        const double yT = w->yScreen(token.sel.yTop());
        const double yB = w->yScreen(token.sel.yBot());
        const QRect bounds(xL, yT, xR-xL, yB-yT);

        switch(token.type){
            case TokenTypes::TOKEN_SETTINGS:{
                const double x = w->xModel(pt.x());
                const double y = w->yModel(pt.y());
                const QString tooltip = reinterpret_cast<Typeset::SettingsConstruct*>(token.flag)->getTooltip(x, y);
                if(tooltip.isEmpty()) return;
                Typeset::Tooltip::showText(
                    pt,
                    tooltip.toStdString(),
                    w,
                    QRect(pt.x()-2, pt.y()-2, 5, 5));
                return;
            }

            case TokenTypes::FILEPATH:{
                Module& module = *reinterpret_cast<Module*>(token.flag);
                const std::string title = module.path().empty() ? "Not saved" : pathToUtf8(module.path());
                Typeset::Tooltip::showText(pt, title, w, bounds, module.docstring);
                return;
            }

            case TokenTypes::IDENTIFIER:
                resolveTooltipSymbol(pt, index, w, bounds);
                return;

            case TokenTypes::CAP:
            case TokenTypes::CONJUNCTION:
            case TokenTypes::CUP:
            case TokenTypes::DISJUNCTION:
            case TokenTypes::DOTPRODUCT:
            case TokenTypes::EQUALS:
            case TokenTypes::GREATER:
            case TokenTypes::GREATEREQUAL:
            case TokenTypes::LESS:
            case TokenTypes::LESSEQUAL:
            case TokenTypes::MULTIPLY:
            case TokenTypes::PLUS:
            case TokenTypes::TIMES:{
                ParseNode pn = token.pn;
                if(pn == nullptr) return;
                w->hovered_words.push_back(parseTree().getSelection(pn));
                // EVENTUALLY: do something better here to show the parse node
                w->hovered_words.push_back(token.sel);
                for(size_t i = token.flag; i != index; i = tokens[i].flag)
                    w->hovered_words.push_back(tokens[i].sel);

                if(!shared_resources->isCompiled()) return;
                TypeIndex type_index = shared_resources->parse_tree.getInferredType(pn);
                std::string out = "Type: ";
                shared_resources->ts.writeType(type_index, out);
                shared_resources->writeValueTooltip(pn, out);
                Typeset::Tooltip::showText(pt, out, w, bounds);

                // EVENTUALLY: get the value
                w->update();

                return;
            }

            case TokenTypes::INTEGER:
            case TokenTypes::TOKEN_BINOMIAL:
            case TokenTypes::TOKEN_FRACTION:
            case TokenTypes::TOKEN_MATRIX:
            case TokenTypes::TOKEN_NRT:
            case TokenTypes::TOKEN_SQRT: {
                ParseNode pn = token.pn;
                if(pn == nullptr) return;
                w->hovered_words.push_back(parseTree().getSelection(pn));
                // EVENTUALLY: do something better here to show the parse node
                // w->hovered_words.push_back(token.sel);
                // for(size_t i = token.flag; i != index; i = tokens[i].flag)
                //     w->hovered_words.push_back(tokens[i].sel);

                if(!shared_resources->isCompiled()) return;
                TypeIndex type_index = shared_resources->parse_tree.getInferredType(pn);
                std::string out = "Type: ";
                shared_resources->ts.writeType(type_index, out);
                shared_resources->writeValueTooltip(pn, out);
                Typeset::Tooltip::showText(pt, out, w, bounds);

                // EVENTUALLY: get the value
                w->update();

                return;
            }

            case TokenTypes::LEFTPAREN:
            case TokenTypes::RIGHTPAREN:{
                ParseNode pn = token.pn;
                if(pn == nullptr) return;

                if(parseTree().getOp(pn) == Code::OP_GROUP_PAREN){
                    w->hovered_words.push_back(parseTree().getSelection(pn));
                    // EVENTUALLY: do something better here to show the parse node
                    w->hovered_words.push_back(token.sel);
                    for(size_t i = token.flag; i != index; i = tokens[i].flag)
                        w->hovered_words.push_back(tokens[i].sel);

                    if(!shared_resources->isCompiled()) return;
                    TypeIndex type_index = shared_resources->parse_tree.getInferredType(pn);
                    std::string out = "Type: ";
                    shared_resources->ts.writeType(type_index, out);
                    shared_resources->writeValueTooltip(pn, out);
                    Typeset::Tooltip::showText(pt, out, w, bounds);

                    // EVENTUALLY: get the value
                    w->update();
                }

                return;
            }

            case TokenTypes::APPROX:
            case TokenTypes::ARCCOS:
            case TokenTypes::ARCCOSH:
            case TokenTypes::ARCCOT:
            case TokenTypes::ARCCOTH:
            case TokenTypes::ARCCSC:
            case TokenTypes::ARCCSCH:
            case TokenTypes::ARCSEC:
            case TokenTypes::ARCSECH:
            case TokenTypes::ARCSIN:
            case TokenTypes::ARCSINH:
            case TokenTypes::ARCTAN:
            case TokenTypes::ARCTAN2:
            case TokenTypes::ARCTANH:
            case TokenTypes::CARET:
            case TokenTypes::COMPERRFUNC:
            case TokenTypes::COS:
            case TokenTypes::COSH:
            case TokenTypes::COT:
            case TokenTypes::COTH:
            case TokenTypes::CSC:
            case TokenTypes::CSCH:
            case TokenTypes::DIVIDE:
            case TokenTypes::ERRORFUNCTION:
            case TokenTypes::EXCLAM:
            case TokenTypes::EXP:
            case TokenTypes::FORWARDSLASH:
            case TokenTypes::LOG:
            case TokenTypes::MEMBER:
            case TokenTypes::MINUS:
            case TokenTypes::NATURALLOG:
            case TokenTypes::NOT:
            case TokenTypes::NOTAPPROX:
            case TokenTypes::NOTEQUAL:
            case TokenTypes::NOTIN:
            case TokenTypes::PERCENT:
            case TokenTypes::PERIOD:
            case TokenTypes::SEC:
            case TokenTypes::SECH:
            case TokenTypes::SGN:
            case TokenTypes::SIN:
            case TokenTypes::SINH:
            case TokenTypes::TAN:
            case TokenTypes::TANH:
            case TokenTypes::TOKEN_BIGPROD2:
            case TokenTypes::TOKEN_BIGSUM2:
            case TokenTypes::TOKEN_CASES:{
                ParseNode pn = token.pn;
                if(pn == nullptr) return;
                w->hovered_words.push_back(parseTree().getSelection(pn));
                // EVENTUALLY: do something better here to show the parse node
                w->hovered_words.push_back(token.sel);

                if(!shared_resources->isCompiled()) return;
                TypeIndex type_index = shared_resources->parse_tree.getInferredType(pn);
                std::string out = "Type: ";
                shared_resources->ts.writeType(type_index, out);
                shared_resources->writeValueTooltip(pn, out);
                Typeset::Tooltip::showText(pt, out, w, bounds);

                w->update();

                return;
            }

            case TokenTypes::DOUBLEBAR:{
                ParseNode pn = token.pn;
                if(pn == nullptr) return;
                w->hovered_words.push_back(parseTree().getSelection(pn));
                // EVENTUALLY: do something better here to show the parse node
                w->hovered_words.push_back(token.sel);

                // EVENTUALLY: get the value
                Typeset::Tooltip::showText(pt, "Unary Op", w, bounds);
                w->update();

                return;
            }

            case TokenTypes::DOUBLESTRUCK_D:
            case TokenTypes::PARTIAL:
            case TokenTypes::TOKEN_INTEGRAL0:
            case TokenTypes::TOKEN_INTEGRAL2:
            case TokenTypes::TOKEN_LIMIT:{
                ParseNode pn = token.pn;
                if(pn == nullptr) return;
                w->hovered_words.push_back(parseTree().getSelection(pn));

                Typeset::Tooltip::showText(pt, "Op", w, bounds);
                w->update();

                return;
            }

            case TokenTypes::EMPTYSET:
                Typeset::Tooltip::showText(
                    pt, "∅ ≔ {}", w, bounds,
                    "Built-in: Empty set, a set containing no elements");
                return;

            // EVENTUALLY: this should be parse node
            case TokenTypes::DOUBLESTRUCK_R:
                Typeset::Tooltip::showText(
                    pt, "ℝ", w, bounds,
                    "Built-in: Real numbers set");
                return;

            default: break;
        }
    }

    Forscape::Typeset::Tooltip::hideText();
}

void Module::resolveTooltipSymbol(QPoint pt, size_t index, Typeset::Editor* w, const QRect& bounds) {
    const auto& token = tokens[index];
    assert(token.type == TokenTypes::IDENTIFIER);

    const ParseNode pn = token.pn;
    if(pn == nullptr) return;

    switch (parseTree().getOp(pn)) {
        case Code::OP_IDENTIFIER:
        case Code::OP_SYMBOLIC_VAR:
            resolveTooltipSymbol(pt, getSymbol(index), pn, w, bounds);
            return;

        case Code::OP_ACCESSED_VAR:
            resolveTooltipSymbol(pt, parseTree().getSym(pn), pn, w, bounds);
            return;

        case Code::OP_IDENTITY_AUTOSIZE:
        case Code::OP_IDENTITY_MATRIX:
        case Code::OP_UNIT_VECTOR:
        case Code::OP_UNIT_VECTOR_AUTOSIZE:{
            w->hovered_words.push_back(parseTree().getSelection(pn));
            if(!shared_resources->isCompiled()) return;

            TypeIndex type_index = shared_resources->parse_tree.getInferredType(pn);
            std::string out = "Type: ";
            shared_resources->ts.writeType(type_index, out);
            shared_resources->writeValueTooltip(pn, out);
            Typeset::Tooltip::showText(pt, out, w, bounds);

            w->update();

            return;
        }

        case Code::OP_PI:
            Typeset::Tooltip::showText(
                pt, "π\n≈ 3.141593", w, bounds,
                "Built-in: Pi, the ratio of a circle's circumference to its diameter");
            return;

        case Code::OP_IMAGINARY:
            Typeset::Tooltip::showText(
                pt, "i ≔ ⁜sqrt⏴-1⏵", w, bounds,
                "Built-in: the unit imaginary number");
            return;

        case Code::OP_EULERS_NUMBER:
            Typeset::Tooltip::showText(
                pt, "e\n≈ 2.718281", w, bounds,
                "Built-in: Euler's number, special for the properties that ⁜frac⏴ⅆ⏵⏴ⅆx⏵e⁜^⏴x⏵ = x\n"
                "and e⁜^⏴iπ⏵ + 1 = 0");
            return;

        case Code::OP_GOLDEN_RATIO:
            Typeset::Tooltip::showText(
                pt, "φ ≔ ⁜frac⏴1 + ⁜sqrt⏴5⏵⏵⏴2⏵\n  ≈ 1.618034", w, bounds,
                "Built-in: Golden ratio");
            return;

        case Code::OP_SPEED_OF_LIGHT:
            Typeset::Tooltip::showText(
                pt, "c\n≈ 2.997925 × 10⁜^⏴8⏵ m/s", w, bounds,
                "Built-in: Speed of light");
            return;

        case Code::OP_PLANCK_CONSTANT:
            Typeset::Tooltip::showText(
                pt, "ℎ\n≈ 6.626070 × 10⁜^⏴-34⏵ m⁜^⏴2⏵kg/s", w, bounds,
                "Built-in: Planck constant");
            return;

        case Code::OP_REDUCED_PLANCK_CONSTANT:
            Typeset::Tooltip::showText(
                pt, "ℏ ≔ ℎ/(2π)\n  ≈ 1.054572 × 10⁜^⏴-34⏵ m⁜^⏴2⏵kg/s", w, bounds,
                "Built-in: Planck constant");
            return;

        case Code::OP_STEFAN_BOLTZMANN_CONSTANT:
            Typeset::Tooltip::showText(
                pt, "σ\n≈ 5.670374 × 10⁜^⏴-8⏵ W m⁜^⏴-2⏵ K⁜^⏴-2⏵", w, bounds,
                "Built-in: Stefan-Boltzmann constant");
            return;

        case Code::OP_GRAVITY:
            Typeset::Tooltip::showText(
                pt, "g\n≈ 9.80665 m/s⁜^⏴2⏵", w, bounds,
                "Built-in: gravitational acceleration on the Earth's surface");
            return;
    }
}

void Module::resolveTooltipSymbol(
    QPoint pt, const Symbol* sym, ParseNode pn, Typeset::Editor* w, const QRect& bounds) {
    if(sym == nullptr) return;

    std::string comment;
    std::string type_str;
    const bool compiled = shared_resources->isCompiled();
    if(compiled){
        const auto& ts = shared_resources->ts;
        auto& parse_tree = shared_resources->parse_tree;
        TypeIndex type = parse_tree.getInferredType(pn);
        switch(ts.getTypeKindIndex(type)){
            case TKI_Object: {
                const size_t class_index = ts.getObjectClassPtr(type);
                type_str = symbols()[class_index]->str();
                break;

                // EVENTUALLY: you struggle here where the type system isn't cleanly separated from Forscape.
            }

            case TKI_Function: {
                ParseNode fn = ts.getFuncNode(type);
                ParseNode params = parse_tree.arg<2>(fn);
                const size_t nargs = parse_tree.getNumArgs(params);
                const size_t nval = ts.getNumValCap(type);
                const size_t nref = ts.getNumRefCap(type);
                if(nref){
                    type_str += '{';
                    for(size_t i = 0; i < nref; i++){
                        if(i > 0) type_str += ", ";
                        ts.writeType(ts.getRefCapType(type, i), type_str);
                    }
                    type_str += '}';
                }

                if(nval){
                    type_str += '[';
                    for(size_t i = 0; i < nval; i++){
                        if(i > 0) type_str += ", ";
                        ts.writeType(ts.getValCapType(type, i), type_str);
                    }
                    type_str += ']';
                }

                type_str += '(';
                for(size_t i = 0; i < nargs; i++){
                    if(i > 0) type_str += ", ";
                    ParseNode param = parse_tree.arg(params, i);
                    if(parse_tree.getOp(param) == Code::OP_EQUAL)
                        param = parse_tree.arg(param, 0);
                    if(parse_tree.getOp(param) == Code::OP_IN)
                        param = parse_tree.arg(param, 0);
                    type_str += parse_tree.getSelection(param).str();
                    type_str += ": ";
                    ts.writeType(parse_tree.getInferredType(param), type_str);
                }
                type_str += ") → ";
                ts.writeType(ts.getReturnType(type), type_str);
                break;

                // EVENTUALLY: the holes really show here - this isn't recursive for function parameter types
            }

            default: ts.writeType(type, type_str);
        }
    }

    const Typeset::Selection* sym_comment = sym->getComment();
    if(sym_comment) comment = sym_comment->str();

    // EVENTUALLY: what gets shown here?
    std::string text = sym->sel().str();
    if(!type_str.empty()) text += ": " + type_str;
    if(compiled) shared_resources->writeValueTooltip(pn, text);
    Typeset::Tooltip::showText(pt, text, w, bounds, comment);

    symTable().getLocalUsages(sym, w->hovered_words);
    w->update();
}

void Module::findUsages(const Typeset::Marker& marker) const noexcept {
    const auto indices = marker.cacheIndices();
    if(findUsages(indices.second)) return;
    findUsages(indices.first);
}

bool Module::findUsages(size_t index) const noexcept {
    if(index == NONE) return false;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::IDENTIFIER:
            if(const Symbol* sym = getSymbol(index)){
                CodeAction::findUsages(*sym);
                return true;
            }else return false;

        default: break;
    }

    return false;
}

void Module::followSymbol(const Typeset::Marker& marker) const noexcept {
    const auto indices = marker.cacheIndices();
    if(followSymbol(indices.second)) return;
    followSymbol(indices.first);
}

bool Module::followSymbol(size_t index) const noexcept {
    if(index == NONE) return false;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::FILEPATH:
            CodeAction::goToFile(*reinterpret_cast<Module*>(token.flag));
            return true;

        case TokenTypes::IDENTIFIER:
            if(const Symbol* sym = getSymbol(index)){
                CodeAction::goToDefinition(*sym);
                return true;
            }else return false;

        default: break;
    }

    return false;
}

void Module::renameIdentifier(const Typeset::Marker& marker) const noexcept {
    const auto indices = marker.cacheIndices();
    if(renameIdentifier(indices.second)) return;
    renameIdentifier(indices.first);
}

bool Module::renameIdentifier(size_t index) const noexcept {
    if(index == NONE) return false;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::IDENTIFIER:
            if(const Symbol* sym = getSymbol(index)){
                CodeAction::renameVariable(*sym);
                return true;
            }else return false;

        default: break;
    }

    return false;
}

AutocompleteCategory Module::getAutocompletePool(
        std::vector<std::string>& candidate_pool,
        const Typeset::Marker& marker,
        const Typeset::Selection& search_phrase,
        bool allow_no_hint) {
    const size_t token_index = tokenIndexToLeft(marker);
    if(token_index != NONE){
        const Token& token = tokens[token_index];
        switch(token.type){
            case TokenTypes::FROM:
                getAutocompletePaths(candidate_pool, search_phrase);
                return AutocompleteFrom;

            case TokenTypes::IMPORT: {
                ParseNode pn = token.pn;
                if(pn == nullptr) return AutocompleteFile;

                switch (parseTree().getOp(pn)) {
                    case Code::OP_IMPORT:
                        getAutocompletePaths(candidate_pool, search_phrase);
                        return AutocompleteFile;

                    case Code::OP_FROM_IMPORT: {
                        ParseNode file = parseTree().arg<0>(pn);
                        if(parseTree().getOp(file) != Code::OP_FILE_REF) return AutocompleteDefault;
                        const size_t module_id = parseTree().getModuleId(file);
                        Module* module = project.getModule(module_id);
                        assert(module);
                        module->getGlobalVariables(candidate_pool);
                        return AutocompleteFromImport;
                    }

                    default: break;
                }
                break;
            }

            case TokenTypes::COMMA: {
                ParseNode pn = token.pn;
                if(pn == nullptr || parseTree().getOp(pn) != Code::OP_FROM_IMPORT) break;
                ParseNode file = parseTree().arg<0>(pn);
                if(parseTree().getOp(file) != Code::OP_FILE_REF) return AutocompleteDefault;
                const size_t module_id = parseTree().getModuleId(file);
                Module* module = project.getModule(module_id);
                assert(module);
                module->getGlobalVariables(candidate_pool);
                return AutocompleteFromImport;

                // EVENTUALLY: what if from-import supports newlines? Is this still the right approach?
            }

            case TokenTypes::PERIOD:{
                const ParseNode pn = token.pn;
                if(pn == nullptr || parseTree().getOp(pn) != Code::OP_SCOPE_ACCESS) return AutocompleteDefault;

                const size_t module_id = symbol_lexical_resolver.getModuleId(pn);
                if(module_id != NONE){
                    project.getModule(module_id)->getGlobalVariables(candidate_pool);
                    return AutocompleteDefault;
                }

                if(!shared_resources->isCompiled()) return AutocompleteDefault;
                const ParseNode lhs = parseTree().arg<0>(pn);
                const TypeIndex type_index = parseTree().getInferredType(lhs);
                const TypeKindIndex type_kind = shared_resources->ts.getTypeKindIndex(type_index);
                switch (type_kind) {
                    case TKI_Object:
                        shared_resources->symbol_table.getClassMembers(
                            shared_resources->ts.getObjectClassPtr(type_index),
                            candidate_pool);
                        return AutocompleteDefault;
                    case TKI_Class:
                        shared_resources->symbol_table.getClassMembers(
                            shared_resources->ts.getClassPtr(type_index),
                            candidate_pool);
                        return AutocompleteDefault;
                    default: return AutocompleteDefault;
                }
            }

            default: break;
        }
    }

    if(search_phrase.isEmpty() && !allow_no_hint) return AutocompleteDefault;

    // EVENTUALLY: when should keywords be added?
    for(const auto& entry : scanner.keywords)
        candidate_pool.push_back(std::string(entry.first));

    //Add predefined variables
    for(const auto& entry : symbol_lexical_resolver.predef)
        candidate_pool.push_back(std::string(entry.first));

    // Add variables in scope
    symTable().populateVariablesInScope(candidate_pool, marker);

    return AutocompleteDefault;
}

void Module::getGlobalVariables(std::vector<std::string>& candidate_pool){
    for(const auto& entry : symTable().lexical_map)
        candidate_pool.push_back(entry.first.str());
}

static bool notPiFile(const std::string& str) noexcept {
    if(str.size() < 3) return true;
    return std::string_view(str.data() + str.size() - 3) != ".π";
}

void Module::getAutocompletePaths(std::vector<std::string>& candidate_pool, Typeset::Selection search_phrase) {
    Typeset::Marker& left = search_phrase.left;
    while(left.charLeft() != ' ') left.index--;
    Typeset::Marker& right = search_phrase.right;
    while(right.notAtTextEnd() && right.charRight() != ' ') right.index++;

    const std::filesystem::path phrase_path = utf8ToPath(search_phrase.str());
    std::filesystem::path dir = autocompleteDir() / phrase_path;
    if(phrase_path.has_filename()) dir = dir.parent_path();

    if(!std::filesystem::exists(dir)) return;

    for(auto const& dir_entry : std::filesystem::directory_iterator{dir}){
        std::error_code ec;
        if(!source_file_document.path.empty() && std::filesystem::equivalent(dir_entry.path(), source_file_document.path, ec))
            continue;
        const std::string candidate = pathToUtf8(dir_entry.path().filename());
        const bool is_candidate_dir = dir_entry.is_directory();
        if((notPiFile(candidate) && !is_candidate_dir)) continue;
        candidate_pool.push_back(candidate + (is_candidate_dir ? "/" : ""));
    }
}

size_t Module::getNumSpacesForNewline(const Typeset::Marker& marker) const noexcept {
    assert(marker.text->isTopLevel());

    return parseTree().getNumSpacesForNewline(marker);
}

const std::vector<Error>& Module::getErrors() const noexcept {
    return errors;
}

const std::vector<Error>& Module::getWarnings() const noexcept {
    return warnings;
}

const ModuleError* Module::getModuleErrors() const noexcept {
    return shared_resources->error_list.getHead();
}

const ModuleError* Module::getModuleWarnings() const noexcept {
    return shared_resources->warning_list.getHead();
}

const Error* Module::getRuntimeError() const noexcept {
    return runtime_error ? &*runtime_error : nullptr;
}

void Module::setRuntimeError(const Error& err) {
    runtime_error = err;
}

void Module::clearRuntimeError() noexcept {
    runtime_error.reset();
}

const Symbol& Module::fileSymbol() const noexcept {
    return symTable().file_entry;
}

std::filesystem::path Module::autocompleteDir() const {
    return (path().empty() ? project.entryPoint().path() : path()).parent_path();
}

void Module::showDot() {
    std::string dot_str;
    DotGenerator(*shared_resources.get(), dot_str).write();

    QGraphvizCall::GraphVizView* view = new QGraphvizCall::GraphVizView();
    view->update(toQString(dot_str));
    view->show();
}

void Module::populateHighlightWords(std::vector<Typeset::Selection>& highlighted, size_t index) {
    if(index == NONE) return;

    const auto& token = tokens[index];
    switch (token.type) {
        case TokenTypes::FILEPATH:
            highlighted.push_back(token.sel);
            break;

        case TokenTypes::IDENTIFIER:
            if(const Symbol* sym = getSymbol(index))
                symTable().getLocalUsages(sym, highlighted);
            break;

        default: break;
    }
}

void Module::populateGroupings(
        size_t index,
        bool cursor_is_left,
        std::vector<Typeset::Selection>& groupings,
        std::vector<Typeset::Construct*>& construct_groupings) {
    if(index == NONE) return;

    const Token token = tokens[index];

    switch (token.type) {
        case TokenTypes::TOKEN_BINOMIAL:
        case TokenTypes::TOKEN_MATRIX:
            construct_groupings.push_back(token.sel.left.text->nextConstructAsserted());
            break;

        case TokenTypes::TOKEN_INTEGRAL0:
        case TokenTypes::TOKEN_INTEGRAL1:
        case TokenTypes::TOKEN_INTEGRAL2:
        case TokenTypes::TOKEN_DOUBLEINTEGRALCONV0:
        case TokenTypes::TOKEN_DOUBLEINTEGRALCONV1:
            if(!cursor_is_left || token.flag == NONE) return;
            construct_groupings.push_back(token.sel.left.text->nextConstructAsserted());
            groupings.push_back(tokens[token.flag].sel);
            break;

        case TokenTypes::DOUBLESTRUCK_D:
            if(cursor_is_left || token.flag == NONE) return;
            construct_groupings.push_back(tokens[token.flag].sel.left.text->nextConstructAsserted());
            groupings.push_back(token.sel);
            break;

        case TokenTypes::RIGHTPAREN:
        case TokenTypes::RIGHTBRACKET:
        case TokenTypes::RIGHTBRACE:
        case TokenTypes::RIGHTANGLE:
        case TokenTypes::RIGHTCEIL:
        case TokenTypes::RIGHTFLOOR:
        case TokenTypes::RIGHTDOUBLEBRACE:
        case TokenTypes::RIGHTDOUBLEANGLE:
        case TokenTypes::GREATER:
            if(cursor_is_left || token.flag == NONE) return;
            groupings.push_back(token.sel);
            groupings.push_back(tokens[token.flag].sel);
            break;

        case TokenTypes::LEFTPAREN:
        case TokenTypes::LEFTBRACKET:
        case TokenTypes::LEFTBRACE:
        case TokenTypes::LEFTANGLE:
        case TokenTypes::LEFTCEIL:
        case TokenTypes::LEFTFLOOR:
        case TokenTypes::LEFTDOUBLEBRACE:
        case TokenTypes::LEFTDOUBLEANGLE:
        case TokenTypes::LESS:
            if(!cursor_is_left || token.flag == NONE) return;
            groupings.push_back(token.sel);
            groupings.push_back(tokens[token.flag].sel);
            break;

        case TokenTypes::BAR:
        case TokenTypes::DOUBLEBAR:
            if(token.flag == NONE || cursor_is_left != (index < token.flag)) return;
            groupings.push_back(token.sel);
            groupings.push_back(tokens[token.flag].sel);
            break;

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

size_t Module::tokenIndexToLeft(const Typeset::Marker& marker) const noexcept {
    const auto& cache = marker.text->code_model_cache.entries;
    for(auto it = cache.crbegin(); it != cache.crend(); it++)
        if(it->text_end <= marker.index) return it->index;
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
    symbol_lexical_resolver.resetOnAffected();
    // EVENTUALLY: remove relevant whole-project symbol resolution errors
}

void Module::resetOnEdit() {
    docstring.clear();
    breakImportLinks();
    tokens.clear();
    errors.clear();
    warnings.clear();
    runtime_error.reset();

    source_file_document.clearCodeModelCaches();
}

void Module::runCompilerLocalStages() {
    shared_resources->is_final = true;  // Indicate the resource is overwritten
    shared_resources = std::make_shared<ModuleSharedResources>();
    shared_resources->module_id = module_id;
    shared_resources->module = this;

    scanner.scan();
    parser.parse(shared_resources->parse_tree);
    symbol_lexical_resolver.resolveLocal(shared_resources->parse_tree, shared_resources->symbol_table);

    // Alter data structures to use pointers rather than indices
    shared_resources->finalizeLocalStage();

    if(!errors.empty()) shared_resources->first_error = &errors.front();
}

void Module::runExternalReferenceResolution() {
    symbol_lexical_resolver.resolveGlobal();
}

void Module::snapshotImportsToSharedResources() {
    shared_resources->import_module_ids.clear();
    shared_resources->import_module_ids.reserve(imports.size());
    for(const Module* imported : imports)
        shared_resources->import_module_ids.push_back(imported->module_id);
}

void Module::applyDeferredFormats() {
    if(!shared_resources->isCompiled() || shared_resources->formats_applied) return;
    shared_resources->formats_applied = true;
    for(const auto& fmt : shared_resources->deferred_formats)
        fmt.sel.format(fmt.type);
}

void Module::breakImportLinks() {
    for(Module* imported_module : imports) imported_module->imported_by.erase(this);
    imports.clear();
}

Module* Module::import(const Typeset::Selection& sel) {
    std::string_view path = sel.strView();

    if(path.empty()){
        error(sel.left, Code::EXPECTED_FILEPATH);
        return nullptr;
    }

    auto [result, module] = project.getImport(autocompleteDir(), path);
    switch (result) {
        case Success:
            if(module == this){
                error(sel, Code::SELF_IMPORT);
                return nullptr;
            }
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

void Module::fixSubIdDocMap(ParseNode pn) {
    // Update doc map so that all elements of a scripted identifier, e.g. "rₒ", map to the
    // same resolved variable.
    const Typeset::Selection sel = parseTree().getSelection(pn);
    assert(sel.isPhraseSelection());
    Typeset::Text* main_text = sel.left.text;
    Typeset::Construct* subscript = main_text->nextConstructAsserted();
    Typeset::Text* subscript_text = subscript->frontTextAsserted();
    updateSubIdToken(main_text->code_model_cache.entries.back().index, pn, sel);
    updateSubIdToken(subscript->code_model_cache.index, pn, sel);
    updateSubIdToken(subscript_text->code_model_cache.entries[0].index, pn, sel);

    sel.format(SEM_ID);
}

void Module::updateSubIdToken(
        size_t token_index, ParseNode pn, const Typeset::Selection& sel) noexcept {
    Token& token = tokens[token_index];
    token.type = TokenTypes::IDENTIFIER;
    token.pn = pn;
    token.sel = sel;
}

void Module::liftSource(ParseNode pn) {
    shared_resources->liftSourceAndLinkPn(pn);
}

void Module::liftSourcePhrase(ParseNode pn) {
    shared_resources->liftSourcePhraseAndLinkPn(pn);
}

size_t Module::getNumLiftedPhrases() const noexcept {
    return shared_resources->lifted_source_views.size();
}

void Module::error(const Typeset::Selection& sel, Code::ErrorCode code) {
    errors.push_back(Error(sel, code));
}

void Module::error(const Typeset::Marker& marker, Code::ErrorCode code) {
    error(Typeset::Selection(marker, marker), code);
}

void Module::warn(const Typeset::Selection& sel, Code::ErrorCode code) {
    warnings.push_back(Error(sel, code));
}

void Module::dispatchCompilerWarning(const Selection& sel, SettingId id, Code::ErrorCode code) {
    return dispatchCompilerWarning(Error(sel, code), id);
}

void Module::dispatchCompilerWarning(const Error& error, SettingId id) {
    if(shared_resources->settings.isBehaviourErr(id)) errors.push_back(error);
    else if(shared_resources->settings.isBehaviourWarn(id)) warnings.push_back(error);
}

void Module::shadowError(const Typeset::Selection& outer, const Typeset::Selection& inner) {
    dispatchCompilerWarning(Error(inner, Code::SHADOWING_VAR), SettingId::ScopeShadowing);
    dispatchCompilerWarning(Error(outer, Code::SHADOWED_VAR), SettingId::ScopeShadowing);
}

void Module::registerCommaSeparatedNumber(const Typeset::Selection& sel) {
    source_file_document.registerCommaSeparatedNumber(sel);
}

const Symbol* Module::getSymbol(size_t index) const noexcept {
    const auto& token = tokens[index];
    const ParseNode pn = token.pn;
    if(pn == nullptr) return nullptr;

    switch(parseTree().getOp(pn)){
        case Code::OP_IDENTIFIER:
        case Code::OP_SYMBOLIC_VAR:
        case Code::OP_MAYBE_MEMBER:
            return parseTree().getSym(pn);

        case Code::OP_ACCESSED_VAR: return parseTree().getSym(pn);
        default: return nullptr;
    }
}

Code::ParseTree& Module::parseTree() noexcept {
    return shared_resources->parse_tree;
}

const Code::ParseTree& Module::parseTree() const noexcept {
    return shared_resources->parse_tree;
}

Code::SymbolTable& Module::symTable() noexcept {
    return shared_resources->symbol_table;
}

const Code::SymbolTable& Module::symTable() const noexcept {
    return shared_resources->symbol_table;
}

std::vector<Symbol*>& Module::symbols() noexcept {
    return shared_resources->symbol_table.symbols;
}

const std::vector<Symbol*>& Module::symbols() const noexcept {
    return shared_resources->symbol_table.symbols;
}

Module* Module::getModule(size_t module_id) const noexcept {
    return project.getModule(module_id);
}

}
