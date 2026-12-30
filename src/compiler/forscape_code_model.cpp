#include "forscape_code_model.h"

#include "forscape_project.h"
#include "typeset_model.h"
#include <QAction>
#include <QMenu>

static QAction* action_go_to_file = nullptr;
static QAction* action_find_file_usages = nullptr;
static QAction* action_rename_file = nullptr;
static QAction* action_module_dot_view = nullptr;
static Forscape::Module* module_action_module;

static QAction* action_rename_var = nullptr;
static QAction* action_go_to_definition = nullptr;
static QAction* action_find_usages = nullptr;
static const Forscape::Symbol* var_action_symbol;

static QAction* action_fixit_transpose_t = nullptr;
static const Forscape::Error* error_transpose_t;
static QAction* action_fixit_leading_decimal = nullptr;
static const Forscape::Error* error_leading_decimal;
static QAction* action_shadowed_var_goto = nullptr;
static const Forscape::Selection* shadowed_var;
static QAction* action_shadowing_var_goto = nullptr;
static const Forscape::Selection* shadowing_var;

static Forscape::Project* action_project;
static QAction* action_program_dot_view = nullptr;

void CodeAction::init() {
    action_go_to_file = new QAction("Go to file");
    action_go_to_file->setShortcut(Qt::ALT|Qt::Key_2);  // EVENTUALLY: decide + impl shortcuts
    action_go_to_file->setToolTip("Show the source file in the editor");

    action_find_file_usages = new QAction("Find file usages");
    action_find_file_usages->setShortcut(Qt::ALT|Qt::Key_3);
    action_find_file_usages->setToolTip("Find all places this file is referenced");

    action_rename_file = new QAction("Rename file");
    action_rename_file->setToolTip("Rename the file on disk and update references");

    action_rename_var = new QAction("Rename");
    action_rename_var->setShortcut(Qt::ALT|Qt::Key_1);
    action_rename_var->setToolTip("Rename all occurences in project using code model");

    action_go_to_definition = new QAction("Go to definition");
    action_go_to_definition->setShortcut(Qt::ALT|Qt::Key_2);
    action_go_to_definition->setToolTip("Show the declaration in the editor");

    action_find_usages = new QAction("Find usages");
    action_find_usages->setShortcut(Qt::ALT|Qt::Key_3);
    action_find_usages->setToolTip("Find all places this variable is referenced");


    action_fixit_transpose_t = new QAction("Fix: use \\top '⊤' symbol instead of letter 'T'");
    action_fixit_leading_decimal = new QAction("Fix: prefix decimal number with '0'");
    action_shadowed_var_goto = new QAction("Go to previously declared variable in outer scope");
    action_shadowing_var_goto = new QAction("Go to shadowing variable in inner scope");

    action_module_dot_view = new QAction("Module tree view");
    action_module_dot_view->setToolTip("Visualise the module as a tree");

    action_program_dot_view = new QAction("Program tree view");
    action_program_dot_view->setToolTip("Visualise the program as a tree");
}

QAction& CodeAction::actionGoToFile() noexcept {
    return *action_go_to_file;
}

QAction& CodeAction::actionFileUsages() noexcept {
    return *action_find_file_usages;
}

QAction& CodeAction::actionRenameFile() noexcept {
    return *action_rename_file;
}

void CodeAction::setupGoToFile(QMenu& menu, Forscape::Module& module) {
    menu.addAction(action_go_to_file);
    menu.addAction(action_find_file_usages);
    menu.addAction(action_rename_file);
    module_action_module = &module;
}

Forscape::Module& CodeAction::goToFileDestination() noexcept {
    return *module_action_module;
}

QAction& CodeAction::actionGoToDefinition() noexcept {
    return *action_go_to_definition;
}

void CodeAction::goToFile(Forscape::Module& module) noexcept {
    module_action_module = &module;
    action_go_to_file->trigger();
}

void CodeAction::fileOccurences(std::vector<Forscape::Typeset::Selection>& occurences) {
    module_action_module->fileSymbol().populateProjectOccurences(occurences);
}

std::string CodeAction::fileName() {
    return Forscape::pathToUtf8(module_action_module->source_file_document.path);
}

const std::filesystem::path& CodeAction::filePath() noexcept {
    return module_action_module->source_file_document.path;
}

void CodeAction::setupVariable(QMenu& menu, const Forscape::Symbol& symbol, Forscape::Project& project) {
    menu.addAction(action_rename_var);
    menu.addAction(action_go_to_definition);

    // EVENTUALLY: update this. Type-dependent actions?
    if(symbol.type == Forscape::TypeSystem::MODULE){
        menu.addAction(action_go_to_file);
        const size_t module_id = symbol.module_id;
        module_action_module = project.getModule(module_id);
    }

    menu.addAction(action_find_usages);
    var_action_symbol = &symbol;
}

const Forscape::Selection& CodeAction::varDefinition() noexcept {
    return var_action_symbol->definition();
}

void CodeAction::varOccurences(std::vector<Forscape::Typeset::Selection>& occurences) {
    var_action_symbol->populateProjectOccurences(occurences);
}

void CodeAction::goToDefinition(const Forscape::Symbol& symbol) noexcept {
    var_action_symbol = &symbol;
    action_go_to_definition->trigger();
}

QAction& CodeAction::actionFindUsages() noexcept {
    return *action_find_usages;
}

void CodeAction::findUsages(const Forscape::Symbol& symbol) noexcept {
    var_action_symbol = &symbol;
    action_find_usages->trigger();
}

QAction& CodeAction::actionRenameVar() noexcept {
    return *action_rename_var;
}

void CodeAction::renameVariable(const Forscape::Symbol& symbol) noexcept {
    var_action_symbol = &symbol;
    action_rename_var->trigger();
}

std::string CodeAction::varName() {
    return var_action_symbol->str();
}

QAction& CodeAction::actionFixitTransposeT() noexcept {
    return *action_fixit_transpose_t;
}

void CodeAction::setupFixitTransposeT(QMenu& menu, const Forscape::Error& err){
    error_transpose_t = &err;
    menu.addAction(action_fixit_transpose_t);
}

const Forscape::Selection& CodeAction::selectionTransposeT() noexcept {
    return error_transpose_t->sel;
}

QAction& CodeAction::actionFixitLeadingDecimal() noexcept {
    return *action_fixit_leading_decimal;
}

void CodeAction::setupFixitLeadingDecimal(QMenu& menu, const Forscape::Error& err) {
    error_leading_decimal = &err;
    menu.addAction(action_fixit_leading_decimal);
}

const Forscape::Typeset::Marker& CodeAction::markerLeadingDecimal() noexcept {
    return error_leading_decimal->sel.left;
}

QAction& CodeAction::actionGoToShadowedVar() noexcept {
    return *action_shadowed_var_goto;
}

void CodeAction::setupShadowedGoto(QMenu& menu, const Forscape::Typeset::Selection& shadowed) {
    shadowed_var = &shadowed;
    menu.addAction(action_shadowed_var_goto);
}

const Forscape::Selection& CodeAction::shadowedVar() noexcept {
    return *shadowed_var;
}

QAction& CodeAction::actionGoToShadowingVar() noexcept {
    return *action_shadowing_var_goto;
}

void CodeAction::setupShadowingGoto(QMenu& menu, const Forscape::Typeset::Selection& shadowing) {
    shadowing_var = &shadowing;
    menu.addAction(action_shadowing_var_goto);
}

const Forscape::Selection& CodeAction::shadowingVar() noexcept {
    return *shadowing_var;
}

void CodeAction::setupModuleDotView(QMenu& menu, Forscape::Module& module) {
    module_action_module = &module;
    menu.addAction(action_module_dot_view);
}

void CodeAction::showModuleDotView() {
    module_action_module->showDot();
}

QAction& CodeAction::actionModuleDotView() noexcept {
    return *action_module_dot_view;
}

void CodeAction::setupProgramDotView(QMenu& menu, Forscape::Project& project) {
    action_project = &project;
    menu.addAction(action_program_dot_view);
}

void CodeAction::showProgramDotView() {
    action_project->showDot();
}

QAction& CodeAction::actionProgramDotView() noexcept {
    return *action_program_dot_view;
}
