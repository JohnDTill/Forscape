#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include <forscape_code_model.h>
#include "forscape_message.h"
#include <forscape_serial.h>
#include <forscape_project.h>
#include "typeset_command_global_edit.h"
#include "typeset_command_rename_file.h"
#include <typeset_console.h>
#include <typeset_editor.h>
#include <typeset_line.h>
#include <typeset_model.h>
#include <typeset_painter.h>
#include <typeset_settings.h>
#include <qt_compatability.h>
#include <QBuffer>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QGroupBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QMimeData>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTextStream>
#include <QToolBar>
#include <QVariant>
#include <QVBoxLayout>

#include "mathtoolbar.h"
#include "preferences.h"
#include "project_browser.h"
#include "searchdialog.h"
#include "splitter.h"
#include "tree_report_widget.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#ifdef linux
#define FORSCAPE_WORKAROUND_QT_LINUX_FILETYPE_FILTER_BUG
#endif

#ifdef FORSCAPE_WORKAROUND_QT_LINUX_FILETYPE_FILTER_BUG
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#define FORSCAPE_FILE_TYPE_DESC "Forscape script (*)"
#else
#define FORSCAPE_FILE_TYPE_DESC "Forscape script (*.π)"
#endif

#define PROJECT_ROOT_FILE "project_root_file"
#define ZOOM_EDITOR "editor_zoom"
#define ZOOM_CONSOLE "console_zoom"
#define LINE_NUMBERS_VISIBLE "line_nums_shown"
#define WINDOW_TITLE_SUFFIX " - Forscape"
#define NEW_SCRIPT_TITLE "new script"
#define MATH_TOOLBAR_VISIBLE "math_tb_visible"
#define ACTION_TOOLBAR_VISIBLE "action_tb_visible"
#define PROJECT_BROWSER_VISIBLE "project_tb_visible"
#define WINDOW_STATE "win_state"
#define LAST_DIRECTORY "last_dir"
#define RECENT_PROJECTS "recent"
#define CACHE_AUTORUN "autorun"

using namespace Forscape;

static QTimer* external_change_timer;
static QTimer* thread_message_polling_timer;

static constexpr int EXTERNAL_CHANGE_CHECK_PERIOD_MS = 500;
static constexpr int THREAD_MESSAGE_POLL_PERIOD_MS = 16;

static constexpr int FILE_BROWSER_WIDTH = 200;
static bool program_control_of_hsplitter = false;
static bool program_control_of_vsplitter = false;

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow){
    ui->setupUi(this);
    Typeset::Painter::init();
    #ifdef FORSCAPE_LOAD_WITHOUT_CACHE_DEBUG
    settings.clear(); // To check a fresh install boots; e.g. loading does not have a cache dependency
    #endif

    project = new Forscape::Project();

    external_change_timer = new QTimer(this);
    connect(external_change_timer, &QTimer::timeout, this, &MainWindow::checkForChanges);
    external_change_timer->start(EXTERNAL_CHANGE_CHECK_PERIOD_MS);

    thread_message_polling_timer = new QTimer(this);
    connect(thread_message_polling_timer, &QTimer::timeout, this, &MainWindow::pollForWorkerThreadMessages);
    thread_message_polling_timer->start(THREAD_MESSAGE_POLL_PERIOD_MS);

    horizontal_splitter = new Splitter(Qt::Horizontal, this);
    project_browser = new ProjectBrowser(horizontal_splitter, *project, *this);

    ui->actionGoBack->setIcon(QIcon(":/fonts/arrow_back.svg"));
    ui->actionGoForward->setIcon(QIcon(":/fonts/arrow_forward.svg"));
    horizontal_splitter->addWidget(project_browser);
    connect(horizontal_splitter, SIGNAL(splitterMoved(int, int)), this, SLOT(onSplitterResize(int, int)));
    connect(horizontal_splitter, SIGNAL(splitterDoubleClicked(int)), this, SLOT(setHSplitterDefaultWidth()));

    vertical_splitter = new Splitter(Qt::Vertical, horizontal_splitter);
    horizontal_splitter->addWidget(vertical_splitter);
    setCentralWidget(horizontal_splitter);

    editor = new Typeset::Editor(*project, ui->actionShow_line_numbers);
    setWindowTitle(NEW_SCRIPT_TITLE WINDOW_TITLE_SUFFIX);
    vertical_splitter->addWidget(editor);

    tab_widget = new QTabWidget(this);

    vertical_splitter->addWidget(tab_widget);
    vertical_splitter->setStretchFactor(0, 2);
    vertical_splitter->setStretchFactor(1, 1);
    connect(vertical_splitter, SIGNAL(splitterMoved(int, int)), this, SLOT(onVSplitterResize(int, int)));
    connect(vertical_splitter, SIGNAL(splitterDoubleClicked(int)), this, SLOT(setVSplitterDefaultHeight()));

    console = new Typeset::Console();
    console->setMinimumHeight(40);
    connect(console, &Typeset::Console::stopRequested, this, &MainWindow::on_actionStop_triggered);
    tab_widget->addTab(console, "Console");

    search_report = new TreeReportWidget(*editor, *project, this);
    connect(search_report, SIGNAL(viewRequest(Forscape::Typeset::Model*, size_t)),
            this, SLOT(viewModel(Forscape::Typeset::Model*, size_t)));
    tab_widget->addTab(search_report, "Search");

    compiler_report = new TreeReportWidget(*editor, *project, this);
    tab_widget->addTab(compiler_report, "Compiler");

    connect(tab_widget, SIGNAL(currentChanged(int)), this, SLOT(onTabChanged(int)));

    editor->console = console;

    QGuiApplication::setWindowIcon(QIcon(":/lambda.ico"));

    if(settings.contains(ZOOM_CONSOLE)){
        bool success;
        double old_zoom = settings.value(ZOOM_CONSOLE).toDouble(&success);
        if(success) console->zoom = old_zoom;
        //EVENTUALLY: log error if this fails
    }

    if(settings.contains(ZOOM_EDITOR)){
        bool success;
        double old_zoom = settings.value(ZOOM_EDITOR).toDouble(&success);
        if(success) editor->zoom = old_zoom;
    }

    if(settings.contains(LINE_NUMBERS_VISIBLE)){
        bool line_numbers_visible = settings.value(LINE_NUMBERS_VISIBLE).toBool();
        if(!line_numbers_visible) ui->actionShow_line_numbers->setChecked(false);
    }

    editor->setFocus();

    int id = QFontDatabase::addApplicationFont(":/fonts/toolbar_glyphs.otf");
    assert(id!=-1);
    QString family = QFontDatabase::applicationFontFamilies(id).at(0);
    QFont glyph_font = QFont(family);
    glyph_font.setPointSize(18);

    action_toolbar = addToolBar(tr("Action Toolbar"));
    action_toolbar->setObjectName("action_toolbar");
    action_run = new QAction("ŧ", this);
    action_run->setToolTip(tr("Run script   Ctrl+R"));
    action_run->setFont(glyph_font);
    connect(action_run, &QAction::triggered, this, &MainWindow::onRunOrStopTriggered);
    action_toolbar->addAction(action_run);
    updateRunUiState();

    action_auto_update = new QAction("Ţ", this);
    action_auto_update->setToolTip(tr("Automatically run after edits"));
    action_auto_update->setFont(glyph_font);
    action_auto_update->setShortcuts(QKeySequence::InsertLineSeparator);
    action_auto_update->setCheckable(true);
    action_toolbar->addAction(action_auto_update);

    if(settings.contains(CACHE_AUTORUN))
        action_auto_update->setChecked(settings.value(CACHE_AUTORUN).toBool());

    action_toolbar->addSeparator();

    file_back = new QAction("Ř", this);
    file_back->setToolTip(tr("View the previous file"));
    file_back->setFont(glyph_font);
    file_back->setShortcuts(QKeySequence::InsertLineSeparator);
    file_back->setDisabled(true);
    connect(file_back, &QAction::triggered, this, &MainWindow::on_actionGoBack_triggered);
    action_toolbar->addAction(file_back);

    file_next = new QAction("ř", this);
    file_next->setToolTip(tr("View the next file"));
    file_next->setFont(glyph_font);
    file_next->setShortcuts(QKeySequence::InsertLineSeparator);
    file_next->setDisabled(true);
    connect(file_next, &QAction::triggered, this, &MainWindow::on_actionGoForward_triggered);
    action_toolbar->addAction(file_next);

    connect(editor, SIGNAL(goToModel(Forscape::Typeset::Model*,size_t)),
            this, SLOT(viewModel(Forscape::Typeset::Model*,size_t)));

    connect(editor, SIGNAL(goToSelection(Forscape::Typeset::Selection)),
            this, SLOT(viewSelection(Forscape::Typeset::Selection)));

    if(settings.contains(ACTION_TOOLBAR_VISIBLE)){
        bool visible = settings.value(ACTION_TOOLBAR_VISIBLE).toBool();
        if(!visible){
            ui->actionShow_action_toolbar->setChecked(false);
            action_toolbar->hide();
        }
    }

    math_toolbar = new MathToolbar(this);
    math_toolbar->setObjectName("math_toolbar");
    connect(math_toolbar, SIGNAL(insertFlatText(QString)), this, SLOT(insertFlatText(const QString&)));
    connect(math_toolbar, SIGNAL(insertSerial(QString)), this, SLOT(insertSerial(const QString&)));
    connect(math_toolbar, SIGNAL(insertSerialSelection(QString, QString)),
            this, SLOT(insertSerialSelection(QString, QString)));
    connect(math_toolbar, SIGNAL(insertSettings()), this, SLOT(insertSettings()));
    addToolBarBreak(Qt::ToolBarArea::TopToolBarArea);
    addToolBar(Qt::ToolBarArea::TopToolBarArea, math_toolbar);

    if(settings.contains(MATH_TOOLBAR_VISIBLE)){
        bool visible = settings.value(MATH_TOOLBAR_VISIBLE).toBool();
        if(!visible){
            ui->actionShow_typesetting_toolbar->setChecked(false);
            math_toolbar->hide();
        }
    }

    //Don't apply these regardless of focus
    ui->actionSelect_all->setShortcutContext(Qt::WidgetShortcut);
    ui->actionCopy->setShortcutContext(Qt::WidgetShortcut);
    ui->actionCut->setShortcutContext(Qt::WidgetShortcut);
    ui->actionPaste->setShortcutContext(Qt::WidgetShortcut);
    ui->actionDelete->setShortcutContext(Qt::WidgetShortcut);

    connect(editor, SIGNAL(textChanged()), this, SLOT(onTextChanged()));
    connect(editor, SIGNAL(modelChanged(Forscape::Typeset::Model*)),
            this, SLOT(onModelChanged(Forscape::Typeset::Model*)));

    preferences = new Preferences(settings);
    connect(preferences, SIGNAL(colourChanged()), this, SLOT(onColourChanged()));
    connect(editor, SIGNAL(integralPreferenceChanged(bool)), preferences, SLOT(on_integralCheckBox_toggled(bool)));
    connect(editor, SIGNAL(setCommasInLargeNumbers(bool)), preferences, SLOT(on_numberCommaCheckBox_toggled(bool)));
    onColourChanged();

    search = new SearchDialog(this, editor, settings);
    connect(search, SIGNAL(findAllRequested(std::string)),
            this, SLOT(onFindAllRequested(std::string)));
    connect(search, SIGNAL(findInProjectRequested(std::string)),
            this, SLOT(onFindInProjectRequested(std::string)));
    connect(search, SIGNAL(replaceInProjectRequested(std::string,std::string)),
            this, SLOT(onReplaceInProjectRequested(std::string,std::string)));

    loadGeometry();

    horizontal_splitter->setStretchFactor(0, 0);
    horizontal_splitter->setStretchFactor(1, 1);

    if(settings.contains(PROJECT_BROWSER_VISIBLE) && !settings.value(PROJECT_BROWSER_VISIBLE).toBool()){
        ui->actionShow_project_browser->setChecked(false);
        on_actionShow_project_browser_toggled(false);
    }else{
        on_actionShow_project_browser_toggled(true);
    }

    connect(QGuiApplication::instance(), SIGNAL(commitDataRequest(QSessionManager&)), this, SLOT(onForcedExit()));
    connect(&shutdown_timer, &QTimer::timeout, this, &MainWindow::updateDuringForcedExit);

    loadRecentProjects();

    if(settings.contains(PROJECT_ROOT_FILE)){
        openProject(settings.value(PROJECT_ROOT_FILE).toString());
    }

    if(!project->hasEntryPoint()){
        on_actionNew_Project_triggered();
    }
    resetViewJumpPointElements();

    QAction* new_keyboard_shortcut = new QAction(tr("Create new..."), this);
    new_keyboard_shortcut->setShortcut(QKeySequence::New);
    connect(new_keyboard_shortcut, SIGNAL(triggered()), this, SLOT(onKeyboardNew()));
    addAction(new_keyboard_shortcut);

    // By default there are options to hide the toolbars, but they don't play nicely with custom show/hide options
    setContextMenuPolicy(Qt::NoContextMenu);

    QAction* escape_action = new QAction(this);
    escape_action->setShortcut(Qt::Key_Escape);
    connect(escape_action, SIGNAL(triggered()), this, SLOT(exitFullScreen()));
    addAction(escape_action);

    // Setup code model
    connect(&CodeAction::actionGoToFile(), SIGNAL(triggered(bool)), this, SLOT(onCodeModelGoToFile()));
    connect(&CodeAction::actionFileUsages(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelFileUsages()));
    connect(&CodeAction::actionRenameFile(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelRenameFile()));
    connect(&CodeAction::actionGoToDefinition(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelGoToDefinition()));
    connect(&CodeAction::actionFindUsages(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelFindUsages()));
    connect(&CodeAction::actionRenameVar(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelRenameVariable()));

    connect(&CodeAction::actionFixitTransposeT(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelFixitTransposeT()));
    connect(&CodeAction::actionFixitLeadingDecimal(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelFixitLeadingDecimal()));
    connect(&CodeAction::actionGoToShadowedVar(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelShadowedVarGoto()));
    connect(&CodeAction::actionGoToShadowingVar(), SIGNAL(triggered(bool)),
            this, SLOT(onCodeModelShadowingVarGoto()));

    connect(&CodeAction::actionModuleDotView(), SIGNAL(triggered(bool)),
            this, SLOT(onModuleDotView()));
    connect(&CodeAction::actionProgramDotView(), SIGNAL(triggered(bool)),
            this, SLOT(onProgramDotView()));

    connect(project, SIGNAL(filenameChange(Forscape::Module&)),
            this, SLOT(onFileNameChange()));
}

MainWindow::~MainWindow(){
    settings.setValue(ZOOM_CONSOLE, console->zoom);
    settings.setValue(ZOOM_EDITOR, editor->zoom);
    settings.setValue(LINE_NUMBERS_VISIBLE, editor->lineNumbersShown());
    settings.setValue(MATH_TOOLBAR_VISIBLE, ui->actionShow_typesetting_toolbar->isChecked());
    settings.setValue(ACTION_TOOLBAR_VISIBLE, ui->actionShow_action_toolbar->isChecked());
    settings.setValue(PROJECT_BROWSER_VISIBLE, ui->actionShow_project_browser->isChecked());
    settings.setValue(WINDOW_STATE, QList({QVariant(saveGeometry()), QVariant(saveState())}));
    settings.setValue(RECENT_PROJECTS, recent_projects);
    settings.setValue(CACHE_AUTORUN, action_auto_update->isChecked());
    search->saveSettings(settings);
    delete preferences;
    delete ui;

    project->clear();
    delete project;

    #ifdef TYPESET_MEMORY_DEBUG
    assert(Typeset::Model::all.empty());
    //assert(Typeset::Text::all.empty()); //EVENTUALLY: really tighten down on this
    //assert(Typeset::Construct::all.empty());
    #endif
}

Module& MainWindow::viewedModule() const noexcept {
    return *project->getModule(editor->getModel());
}

void MainWindow::loadGeometry(){
    if(settings.contains(WINDOW_STATE)){
        auto win_state = settings.value(WINDOW_STATE).toList();
        restoreGeometry(win_state[0].toByteArray());
        restoreState(win_state[1].toByteArray());
    }

    if(!isMaximized())
        QTimer::singleShot(1, this, &MainWindow::resizeHackToFixScrollbars);
}

void MainWindow::resizeHackToFixScrollbars(){
    resize(width()+1, height()+1);
    resize(width()-1, height()-1);

    setVSplitterDefaultHeight();
}

void MainWindow::updateViewJumpPointElements() {
    assert(!viewing_chain.empty());
    bool can_go_forward = viewing_index < viewing_chain.size()-1;
    bool can_go_backward = viewing_index > 0;
    ui->actionGoForward->setEnabled(can_go_forward);
    file_next->setEnabled(can_go_forward);
    ui->actionGoBack->setEnabled(can_go_backward);
    file_back->setEnabled(can_go_backward);

    active_file_path = toQString(editor->getModel()->path);
    onTextChanged(false);
}

void MainWindow::resetViewJumpPointElements() {
    viewing_chain.clear();
    viewing_chain.push_back(JumpPoint(editor->getModel(), 0));
    viewing_index = 0;

    ui->actionGoForward->setEnabled(false);
    file_next->setEnabled(false);
    ui->actionGoBack->setEnabled(false);
    file_back->setEnabled(false);
}

void MainWindow::onRunOrStopTriggered(){
    if(run_state == RunState::Idle) run();
    else stop(true);
}

void MainWindow::run(){
    if(run_state != RunState::Idle) return;
    console->clearModel();
    if(Module* mod = project->getModule(editor->getModel())) mod->clearRuntimeError();
    editor->update();
    if(!is_compiled){
        run_state = RunState::PendingRun;
        updateRunUiState();
        return;
    }
    startProgramExecution();
}

void MainWindow::startProgramExecution(){
    run_state = RunState::Running;
    updateRunUiState();
    if(!project->run()){
        run_state = RunState::Idle;
        updateRunUiState();
    }
}

void MainWindow::stop(bool report_to_console){
    if(run_state == RunState::Idle) return;
    const bool was_running = (run_state == RunState::Running);
    run_state = RunState::Idle;
    updateRunUiState();
    if(was_running){
        project->stop();
        if(report_to_console){
            console->appendSerial(console->getModel()->empty()
                ? "Script terminated by user"
                : "\nScript terminated by user");
            console->updateWithoutSignal();
        }
    }
}

void MainWindow::onKeyboardNew() {
    QInputDialog dialog(this);
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    dialog.setWindowTitle("Creation Prompt");
    dialog.setLabelText(tr("Create new..."));
    dialog.setComboBoxItems({
        "Project (" + ui->actionNew_Project->shortcut().toString() + ")",
        "File (" + ui->actionNew->shortcut().toString() + ")",
    });

    const QComboBox* const combo_box = dialog.findChild<QComboBox*>();
    assert( combo_box != nullptr );

    if(dialog.exec() != QDialog::Accepted) return;
    switch( combo_box->currentIndex() ){
        case 0: on_actionNew_Project_triggered(); break;
        case 1: on_actionNew_triggered(); break;
        default: assert(false);
    }
}

void MainWindow::on_actionNew_Project_triggered() {
    if(!editor->isEnabled()) return;

    if(promptForUnsavedChanges("changing project")) return;

    modified_files.clear();

    ui->actionSave->setEnabled(false);
    ui->actionSave_All->setEnabled(false);
    ui->actionReload->setEnabled(false);

    console->clearModel();

    resetViewJumpPointElements();
    stop();
    is_compiled = false;
    Typeset::Model* model = Typeset::Model::fromSerial("");
    const std::vector<Module*>& discovered = project->openProject(*model);
    editor->setModel(model);
    project_browser->openProject(discovered);
    project->clearDiscoveredFileList();
    project_browser->setCurrentlyViewed(project->entryPoint());
    setWindowTitle(NEW_SCRIPT_TITLE WINDOW_TITLE_SUFFIX);
    active_file_path.clear();
    project_path.clear();

    if(recent_projects.empty()) recent_projects.push_back(project_path);

    recent_projects.push_front(project_path);
    if(recent_projects.size() > MAX_STORED_RECENT_PROJECTS) recent_projects.pop_back();
    updateRecentProjectsFromList();

    search_report->clear();

    //onTextChanged();
}

void MainWindow::on_actionNew_triggered(){
    if(!editor->isEnabled()) return;
    Typeset::Model* model = Typeset::Model::fromSerial("");
    Module& module = project->addFileNotOnDisk(*model);
    project_browser->addFiles({&module});
    project_browser->setCurrentlyViewed(module);
    setWindowTitle(NEW_SCRIPT_TITLE WINDOW_TITLE_SUFFIX);
    active_file_path.clear();

    viewModel(model, 0);
}

void MainWindow::hideProjectBrowser() noexcept {
    horizontal_splitter->setSizes({0, width()});
    ui->actionShow_project_browser->setChecked(false);
}

void MainWindow::hideOutputPane() noexcept {
    vertical_splitter->setSizes({height(), 0});
    ui->actionShow_output_pane->setChecked(false);
}

void MainWindow::onCodeModelGoToFile() noexcept {
    viewModel(&CodeAction::goToFileDestination().source_file_document);
}

void MainWindow::onCodeModelFileUsages() noexcept {
    std::vector<Typeset::Selection> usages;
    CodeAction::fileOccurences(usages);
    search_report->reportUsages(usages, CodeAction::fileName(), " as referenced file");
    focusSearchResults();
}

void MainWindow::onCodeModelRenameFile() noexcept {
    const std::filesystem::path& path = CodeAction::filePath();

    Module* renamed_module = project->getModule(path);
    assert(renamed_module);

    const std::filesystem::path filename_with_ext = path.filename();
    std::filesystem::path filename_without_ext = filename_with_ext;
    filename_without_ext.replace_extension();
    const std::string filename = Forscape::pathToUtf8(path.filename());

    std::vector<Typeset::Selection> usages;
    CodeAction::fileOccurences(usages);

    QInputDialog dialog(this);
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    dialog.setWindowTitle(tr("Rename"));
    dialog.setLabelText(tr("New name for") + " \"" + toQString(filename_with_ext) + "\":");
    dialog.setTextValue(toQString(filename_without_ext));
    dialog.setInputMode(QInputDialog::InputMode::TextInput);
    dialog.setFont(QFontDatabase().font("JuliaMono", "Regular", 10));
    if(dialog.exec() != QDialog::Accepted) return;

    std::filesystem::path new_file_name = toCppPath(dialog.textValue());
    std::filesystem::path new_path = path;
    new_path.replace_filename(new_file_name);
    new_path.replace_extension(path.extension());

    if(new_file_name.has_parent_path()){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Path cannot change.");
        messageBox.setFixedSize(500,200);
        return;
    }

    if(new_file_name.has_extension()){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Extension cannot change.");
        messageBox.setFixedSize(500,200);
        return;
    }

    Typeset::CommandRenameFile* global_edit = nullptr;
    bool includes_editor_file = false;
    for(Module* module : project->allModules()){
        std::vector<Typeset::Selection> local_hits;
        for(const auto& usage : usages)
            if(usage.getModel() == &module->source_file_document)
                local_hits.push_back(usage);

        if(local_hits.empty() && module != renamed_module) continue;
        includes_editor_file |= &module->source_file_document == editor->getModel();

        std::sort(local_hits.begin(), local_hits.end(),
                  [](const Typeset::Selection& A, const Typeset::Selection& B){
            return B.left.precedesInclusive(A.left);
        });

        Typeset::Command* local_edit =
            module->source_file_document.getRename(local_hits, new_file_name);

        global_edit = new Typeset::CommandRenameFile(
            local_edit, *module, global_edit, path, new_path);

        module->source_file_document.redo_stack.push_back(global_edit);
    }

    // EVENTUALLY: this is a big workaround for the fact you assumed undo/redo always
    //          has a controller
    if(includes_editor_file)
        editor->redo();
    else if(global_edit){
        Typeset::Controller controller;
        global_edit->module.source_file_document.redo(controller);
    }
}

void MainWindow::onCodeModelGoToDefinition() noexcept {
    const Typeset::Selection& sel = CodeAction::varDefinition();
    Typeset::Line* l = sel.getStartLine();
    Typeset::Model* m = l->parent;
    viewModel(m, l->id);
    editor->getController() = sel;
    editor->updateWithoutSignal();
}

void MainWindow::onCodeModelFindUsages() noexcept {
    std::vector<Typeset::Selection> usages;
    CodeAction::varOccurences(usages);
    search_report->reportUsages(usages, CodeAction::varName(), " as code-model variable");
    focusSearchResults();
}

void MainWindow::onCodeModelRenameVariable() noexcept {
    std::vector<Typeset::Selection> usages;
    CodeAction::varOccurences(usages);

    // EVENTUALLY: allow typeset replacements

    QInputDialog dialog(this);
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    dialog.setWindowTitle(tr("Rename"));
    dialog.setLabelText(tr("New name:"));
    dialog.setInputMode(QInputDialog::InputMode::TextInput);
    if(dialog.exec() != QDialog::Accepted) return;

    const std::string name = toCppString(dialog.textValue());

    if(isIllFormedUtf8(name)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Name is not UTF-8 encoded.");
        messageBox.setFixedSize(500,200);
        return;
    }

    if(!Forscape::isValidSerial(name)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Name does not conform to Forscape encoding.");
        messageBox.setFixedSize(500,200);
        return;
    }

    Typeset::CommandGlobalEdit* global_edit = nullptr;
    bool includes_editor_file = false;
    for(Module* module : project->allModules()){
        std::vector<Typeset::Selection> local_hits;
        for(const auto& usage : usages)
            if(usage.getModel() == &module->source_file_document)
                local_hits.push_back(usage);

        if(local_hits.empty()) continue;
        includes_editor_file |= &module->source_file_document == editor->getModel();

        std::sort(local_hits.begin(), local_hits.end(),
                  [](const Typeset::Selection& A, const Typeset::Selection& B){
            return B.left.precedesInclusive(A.left);
        });

        Typeset::Command* local_edit =
            module->source_file_document.getRename(local_hits, name);

        global_edit = new Typeset::CommandGlobalEdit(
            local_edit, *module, global_edit);

        module->source_file_document.redo_stack.push_back(global_edit);
    }

    // EVENTUALLY: this is a big workaround for the fact you assumed undo/redo always
    //          has a controller
    if(includes_editor_file)
        editor->redo();
    else if(global_edit){
        Typeset::Controller controller;
        global_edit->module.source_file_document.redo(controller);
    }
}

void MainWindow::onCodeModelFixitTransposeT() {
    Typeset::Controller& controller = editor->getController();
    controller = CodeAction::selectionTransposeT();
    controller.insertText("⊤");
    editor->fullUpdate();
}

void MainWindow::onCodeModelFixitLeadingDecimal() {
    Typeset::Controller& controller = editor->getController();
    controller = CodeAction::markerLeadingDecimal();
    controller.insertText("0");
    editor->fullUpdate();
}

void MainWindow::onCodeModelShadowedVarGoto() {
    const Typeset::Selection& shadowed = CodeAction::shadowedVar();
    viewModel(editor->getModel(), shadowed.left.getLine()->id);
    editor->getController() = shadowed;
    editor->update();
}

void MainWindow::onCodeModelShadowingVarGoto() {
    const Typeset::Selection& shadowing = CodeAction::shadowingVar();
    viewModel(editor->getModel(), shadowing.left.getLine()->id);
    editor->getController() = shadowing;
    editor->update();
}

void MainWindow::onModuleDotView() {
    CodeAction::showModuleDotView();
}

void MainWindow::onProgramDotView() {
    CodeAction::showProgramDotView();
}

void MainWindow::onFileNameChange() {
    active_file_path = toQString(editor->getModel()->path);
    project_path = toQString(project->entryPoint().path());
    settings.setValue(PROJECT_ROOT_FILE, project_path);
    onTextChanged(false);
}

void MainWindow::onModuleAboutToBeDeleted(Forscape::Module& module){
    if(editor->getModel() == &module.source_file_document)
        on_actionGo_to_main_file_triggered();
}

void MainWindow::onReplaceInProjectRequested(std::string search_str, std::string replace_str) {
    const bool case_sensitive = search->caseSensitiveActive();
    const bool whole_word = search->wholeWordActive();

    size_t num_hits = 0;
    size_t num_files = 0;

    std::vector<Typeset::Selection> search_hits;

    Typeset::CommandGlobalEdit* global_edit = nullptr;
    bool includes_editor_file = false;
    for(Module* module : project->allModules()){
        search_hits.clear();
        module->source_file_document.search(search_str, search_hits, case_sensitive, whole_word);
        if(search_hits.empty()) continue;
        includes_editor_file |= &module->source_file_document == editor->getModel();
        std::reverse(search_hits.begin(), search_hits.end());
        num_hits += search_hits.size();
        num_files += !search_hits.empty();

        Typeset::Command* local_edit =
            module->source_file_document.getRename(search_hits, replace_str);

        global_edit = new Typeset::CommandGlobalEdit(
            local_edit, *module, global_edit);

        module->source_file_document.redo_stack.push_back(global_edit);
    }

    if(includes_editor_file)
        editor->redo();
    else if(global_edit){
        Typeset::Controller controller;
        global_edit->module.source_file_document.redo(controller);
    }

    search->setStatusTip(
        "Replaced " + QString::number(num_hits) + " occurences in "
                + QString::number(num_files) + " files.");
}

void MainWindow::pollForWorkerThreadMessages() {
    Message msg;
    for(int processed = 0; processed < 64 && project->getThreadMessage(msg); ++processed){
        switch(msg.type){
            case Forscape::MT_CompilationCompleted:
                is_compiled = true;
                updateCompilerTab();
                if(run_state == RunState::PendingRun) startProgramExecution();
                break;

            case Forscape::MT_ProgramFinished:
                onProgramFinish();
                break;

            case Forscape::MT_ProgramStopped:
                onProgramStopped();
                break;

            case Forscape::MT_Error:{
                if(msg.payload.error != nullptr){
                    if(Typeset::Model* err_model = msg.payload.error->sel.getModel()){
                        if(Module* err_mod = project->getModule(err_model)){
                            err_mod->setRuntimeError(*msg.payload.error);
                            editor->update();
                        }
                    }
                }
                console->reportRuntimeError(
                    *project,
                    *editor,
                    project->entryPoint().source_file_document,
                    project->getStackTrace(),
                    *msg.payload.error);
                delete msg.payload.error;
                onProgramFinish();
                const auto console_index = tab_widget->indexOf(console);
                if(tab_widget->currentIndex() != console_index)
                    tab_widget->setTabIcon(console_index, QIcon::fromTheme("dialog-error"));
                break;
            }

            case Forscape::MT_Print:
                printToConsole(msg.payload.str);
                break;

            default: assert(false);
        }
    }
}

void MainWindow::onTabChanged(int index) {
    if(index == 0) tab_widget->setTabIcon(0, QIcon());
}

#ifdef FORSCAPE_WORKAROUND_QT_LINUX_FILETYPE_FILTER_BUG
class FileFilterProxyModel : public QSortFilterProxyModel {
protected:
    virtual bool filterAcceptsRow(int source_row, const QModelIndex& source_parent) const override {
        QModelIndex index0 = sourceModel()->index(source_row, 0, source_parent);
        QFileSystemModel* fileModel = qobject_cast<QFileSystemModel*>(sourceModel());
        QString filename = fileModel->fileName(index0);
        if(!fileModel->isDir(index0)) return filename.endsWith(".π");
        else return QSortFilterProxyModel::filterAcceptsRow(source_row, source_parent);
    }
};

class IconProvider : public QFileIconProvider {
    virtual QIcon icon(const QFileInfo& info) const override {
        if(info.fileName().endsWith(".π")) return QIcon(":/lambda.ico");
        else return QFileIconProvider::icon(info);
    }
};
#endif

void MainWindow::on_actionOpen_triggered(){
    if(!editor->isEnabled()) return;

    #ifdef FORSCAPE_WORKAROUND_QT_LINUX_FILETYPE_FILTER_BUG
    QFileDialog dialog(this);
    dialog.setOption(QFileDialog::DontUseNativeDialog);
    dialog.setFileMode(QFileDialog::FileMode::ExistingFile);
    dialog.setNameFilter(tr(FORSCAPE_FILE_TYPE_DESC));
    dialog.setWindowTitle(tr("Open Project"));
    dialog.setDefaultSuffix("*.π");
    dialog.setViewMode(QFileDialog::Detail);
    dialog.setDirectory(getLastDir());
    dialog.setProxyModel(new FileFilterProxyModel);
    dialog.setIconProvider(new IconProvider);
    if(!dialog.exec()) return;
    QStringList files = dialog.selectedFiles();
    QString path = files.front();
    #else
    QString path = QFileDialog::getOpenFileName(nullptr, tr("Open Project"), getLastDir(), tr(FORSCAPE_FILE_TYPE_DESC));
    if(path.isEmpty()) return;
    #endif

    openProject(path);
}

bool MainWindow::on_actionSave_triggered(){
    if(!editor->isEnabled()) return false;

    if(active_file_path.isEmpty()){
        return savePrompt();
    }else if(saveAs(active_file_path)){
        onTextChanged();
        return true;
    }else{
        assert(false);
        //EVENTUALLY - popup on failure?

        return false;
    }
}

void MainWindow::on_actionSave_As_triggered(){
    if(!editor->isEnabled()) return;

    savePrompt();
}

void MainWindow::on_actionExit_triggered(){
    close();
}

bool MainWindow::savePrompt(){
    if(!editor->isEnabled()) return false;

    #ifdef FORSCAPE_WORKAROUND_QT_LINUX_FILETYPE_FILTER_BUG
    QFileDialog dialog(this);
    dialog.setOption(QFileDialog::DontUseNativeDialog);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::FileMode::AnyFile);
    dialog.setNameFilter(tr(FORSCAPE_FILE_TYPE_DESC));
    dialog.setWindowTitle(tr("Save File"));
    dialog.setDefaultSuffix("*.π");
    dialog.setViewMode(QFileDialog::Detail);
    dialog.selectFile(active_file_path.isEmpty() ? getLastDir() + "/untitled.π" : active_file_path);
    dialog.setProxyModel(new FileFilterProxyModel);
    dialog.setIconProvider(new IconProvider);
    if(!dialog.exec()) return false;
    QStringList files = dialog.selectedFiles();
    QString file_name = files.front();
    #else
    QString prompt_name = active_file_path.isEmpty() ? getLastDir() + "/untitled.π" : active_file_path;
    QString file_name = QFileDialog::getSaveFileName(nullptr, tr("Save File"), prompt_name, tr(FORSCAPE_FILE_TYPE_DESC));
    #endif

    if(file_name.isEmpty()) return false;

    bool anchor_file = active_file_path == project_path;

    const std::filesystem::path path = std::filesystem::weakly_canonical(toCppPath(file_name));
    if(path.stem() == ".π"){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "File must have a name.");
        messageBox.setFixedSize(500,200);
        return false;
    }

    Typeset::Model* saved_model = editor->getModel();
    const bool was_saved = saved_model->isSavedToDisk();

    bool success;
    if(Module* overwritten_module = project->getModule(path)){
        const std::string src = saved_model->toSerial();
        if(!was_saved) project_browser->deleteCurrentlyViewed();
        Typeset::Model& overwritten_model = overwritten_module->source_file_document;
        overwritten_model.clear();
        editor->setModel(&overwritten_model);
        editor->getController().selectAll();
        editor->getController().insertSerial(src);
        overwritten_model.undo_stack.clear();
        reparse(overwritten_module);
        viewModel(&overwritten_model);
        success = true;
        on_actionSave_triggered();
    }else if(was_saved){
        Typeset::Model* new_model = Typeset::Model::fromSerial(editor->toSerial());
        success = saveAsDisk(file_name, new_model);
        if(!success) return false;
        editor->setModel(new_model);
        new_model->path = path;
        project->addFiles({new_model});
        project_browser->addFiles({project->getModule(new_model)});
        saveAsUpdate(file_name, new_model);
        success = true;
    }else{
        success = saveAs(file_name);
    }

    if(success && anchor_file){
        project_path = file_name;
        updateRecentProjectsFromCurrent();
        settings.setValue(PROJECT_ROOT_FILE, project_path);
    }
    return success;
}

bool MainWindow::saveAs(QString path){
    return saveAs(path, editor->getModel());
}

bool MainWindow::saveAs(QString path, Forscape::Typeset::Model* saved_model) {
    if(!saveAsDisk(path, saved_model)) return false;
    saveAsUpdate(path, saved_model);
    return true;
}

bool MainWindow::saveAsDisk(QString path, Forscape::Typeset::Model* model) {
    if(!editor->isEnabled()) return false;

    QFile file(path);

    if(!file.open(QIODevice::WriteOnly | QIODevice::Text)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Could not open \"" + path + "\" to write.");
        messageBox.setFixedSize(500,200);
        return false;
    }

    file.setTextModeEnabled(false);
    QTextStream out(&file);
    #ifdef QT5
    out.setCodec("UTF-8");
    #endif
    out << QByteArray::fromStdString(model->toSerial());

    return true;
}

void MainWindow::saveAsUpdate(QString path, Forscape::Typeset::Model* model) {
    QFile file(path);

    setWindowTitle(file.fileName() + WINDOW_TITLE_SUFFIX);
    if(project_path.isEmpty()){
        settings.setValue(PROJECT_ROOT_FILE, path);
        project_path = path;
    }
    active_file_path = path;
    settings.setValue(LAST_DIRECTORY, QFileInfo(path).absoluteDir().absolutePath());

    // Re-jig the project browser
    std::filesystem::path std_path = std::filesystem::canonical(toCppPath(active_file_path));
    model->write_time = std::filesystem::file_time_type::clock::now();
    if(model->notOnDisk()){
        model->path = std_path;
        project->processSavedModel(model);
    }

    updateRecentProjectsFromCurrent();

    onTextChanged();
}

void MainWindow::openProject(QString path){
    if(promptForUnsavedChanges("changing project")) return;

    std::filesystem::path std_path = toCppPath(path);
    std::ifstream in(std_path);
    if(!in.is_open()){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "Could not open \"" + path + "\" to read.");
        messageBox.setFixedSize(500,200);
        return;
    }

    std::stringstream buffer;
    buffer << in.rdbuf();

    std::string src = buffer.str();
    src.erase( std::remove(src.begin(), src.end(), '\r'), src.end() );

    if(isIllFormedUtf8(src)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "\"" + path + "\" is not UTF-8 encoded.");
        messageBox.setFixedSize(500,200);
        return;
    }

    if(!Forscape::isValidSerial(src)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "\"" + path + "\" does not conform to Forscape encoding.\n"
            "This is caused by corruption, or erroneous typesetting specifiers.");
        messageBox.setFixedSize(500,200);
        return;
    }

    stop();
    is_compiled = false;
    Typeset::Model* model = Typeset::Model::fromSerial(src);
    std_path = std::filesystem::canonical(std_path);
    model->path = std_path;
    const std::vector<Module*>& discovered_files = project->openProject(*model);
    project_browser->openProject(discovered_files);
    project->clearDiscoveredFileList();
    project_browser->setCurrentlyViewed(project->entryPoint());
    editor->setModel(model);

    modified_files.clear();

    setWindowTitle(QFile(path).fileName() + WINDOW_TITLE_SUFFIX);
    settings.setValue(PROJECT_ROOT_FILE, path);
    project_path = path;
    active_file_path = path;
    model->write_time = std::filesystem::file_time_type::clock::now();

    settings.setValue(LAST_DIRECTORY, QFileInfo(path).absoluteDir().absolutePath());

    resetViewJumpPointElements();

    ui->actionSave->setEnabled(false);
    ui->actionSave_All->setEnabled(false);

    updateRecentProjectsFromCurrent();
    console->clearModel();

    search_report->clear();

    onTextChanged(false);
}

void MainWindow::removeModule(Forscape::Module* module) noexcept {
    project->removeModules({module});

    // Remove stale references to the module from the project view history
    auto removed = std::remove_if(viewing_chain.begin(), viewing_chain.end(),
        [module](const JumpPoint& v) noexcept { return v.model == &module->source_file_document; });

    while(removed != viewing_chain.end()){
        viewing_chain.erase(removed);

        for(size_t i = viewing_chain.size(); i-->1;)
            if(viewing_chain[i] == viewing_chain[i-1])
                viewing_chain[i].model = nullptr;

        removed = std::remove_if(viewing_chain.begin(), viewing_chain.end(),
            [](const JumpPoint& v) noexcept { return v.model == nullptr; });
    }

    // EVENTUALLY: global undo/redo commands (e.g. rename variable) have stale references to this module!

    updateViewJumpPointElements();
}

QString MainWindow::getLastDir(){
    if(settings.contains(LAST_DIRECTORY)){
        QString last_dir = settings.value(LAST_DIRECTORY).toString();
        if(std::filesystem::is_directory(toCppString(last_dir))) return last_dir;
    }

    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

void MainWindow::setEditorToModelAndLine(Forscape::Typeset::Model* model, size_t line){
    editor->setModel(model);
    editor->goToLine(line);
    project_browser->updateAppearance();

    if(search->isVisible()) search->updateSelection();
}

void MainWindow::on_actionFind_Replace_triggered(){
    if(!editor->isEnabled()) return;

    search->updateSelection();
    Typeset::Controller& c = editor->getController();
    std::string simple_word = c.isTextSelection() ? c.selectedText() : "";
    search->setWord(toQString(simple_word));
    search->show();
}

void MainWindow::on_actionFind_all_triggered() {
    if(!editor->isEnabled()) return;

    search->updateSelection();
    Typeset::Controller& c = editor->getController();
    std::string simple_word = c.isTextSelection() ? c.selectedText() : "";
    search->findAll(toQString(simple_word));
}

void MainWindow::on_actionReplace_triggered() {
    on_actionFind_Replace_triggered();
    search->setReplaceActive();
}

void MainWindow::on_actionUndo_triggered(){
    if(!editor->isEnabled()) return;

    editor->undo();
    editor->updateModel();
}

void MainWindow::on_actionRedo_triggered(){
    if(!editor->isEnabled()) return;

    editor->redo();
    editor->updateModel();
}

void MainWindow::on_actionCut_triggered(){
    if(!editor->isEnabled()) return;

    editor->cut();
    editor->updateModel();
}

void MainWindow::on_actionCopy_triggered(){
    if(!editor->isEnabled()) return;

    editor->copy();
    editor->updateModel();
}

void MainWindow::on_actionPaste_triggered(){
    if(!editor->isEnabled()) return;

    editor->paste();
    editor->updateModel();
}

void MainWindow::on_actionDelete_triggered(){
    if(!editor->isEnabled()) return;

    editor->del();
    editor->updateModel();
}

void MainWindow::on_actionSelect_all_triggered(){
    if(!editor->isEnabled()) return;

    editor->selectAll();
    editor->updateModel();
}

void MainWindow::on_actionRun_triggered(){
    run();
}

void MainWindow::on_actionStop_triggered(){
    stop(true);
}

void MainWindow::on_actionZoom_in_triggered(){
    editor->zoomIn();
    console->zoomIn();
    editor->update();
    console->update();
}

void MainWindow::on_actionZoom_out_triggered(){
    editor->zoomOut();
    console->zoomOut();
    editor->update();
    console->update();
}

void MainWindow::on_actionReset_zoom_triggered(){
    editor->resetZoom();
    console->resetZoom();
    editor->update();
    console->update();
}

void MainWindow::on_actionShow_line_numbers_toggled(bool checked){
    editor->setLineNumbersVisible(checked);
}

void MainWindow::insertFlatText(const QString& str){
    if(!editor->isEnabled()) return;

    editor->insertText(toCppString(str));
    editor->update();

    onTextChanged();
}

void MainWindow::insertSerial(const QString& str){
    if(!editor->isEnabled()) return;

    editor->insertSerial(toCppString(str));
    editor->update();

    onTextChanged();
}

void MainWindow::insertSerialSelection(const QString& A, const QString& B){
    if(!editor->isEnabled()) return;

    Typeset::Controller& c = editor->getController();
    editor->insertSerial(toCppString(A) + c.selectedText() + toCppString(B));
    c.moveToPrevChar();
    editor->update();

    onTextChanged();
}

void MainWindow::insertSettings() {
    insertSerial(CONSTRUCT_STR SETTINGS_STR OPEN_STR CLOSE_STR);
    Typeset::Construct* settings = editor->getController().getActive().text->prevConstructAsserted();
    Typeset::SettingsConstruct::changeSettings<true>(settings, editor->getController());
    editor->update();
    onTextChanged();
}

void MainWindow::on_actionPNG_triggered(){
    Typeset::Controller c = editor->getController();
    if(!c.hasSelection()) c.selectAll();

    QImage img = c.selection().toPng();
    img.setText("Description", toQString(c.selectedText()));
    img.setText("Title", "ForscapeImage");
    QGuiApplication::clipboard()->setImage(img, QClipboard::Clipboard);
}

void MainWindow::on_actionSVG_Image_triggered(){
    Typeset::Controller c = editor->getController();
    if(!c.hasSelection()) c.selectAll();

    QBuffer b;
    QSvgGenerator generator;
    static constexpr double QSVG_SCALING_CORRECTION_FACTOR = 1.25;
    generator.setResolution(QSVG_SCALING_CORRECTION_FACTOR*generator.resolution());
    generator.setDescription(toQString(c.selectedText()));
    generator.setTitle("ForscapeSvg");
    generator.setOutputDevice(&b);
    c.selection().toSvg(generator);
    QMimeData* d = new QMimeData();
    d->setData("image/svg+xml", b.buffer());
    QApplication::clipboard()->setMimeData(d, QClipboard::Clipboard);
}

void MainWindow::on_actionTeX_triggered(){
    std::cout << "Implement this (MainWindow, Line " << __LINE__ << ")" << std::endl;
}

void MainWindow::on_actionUnicode_triggered(){
    std::string str;
    const bool success = editor->getController().selection().convertToUnicode(str);
    if(success){
        QApplication::clipboard()->setText(toQString(str));
    }else{
        QMessageBox messageBox;
        messageBox.warning(nullptr, "Warning", "Selected text cannot be converted to unicode.");
        messageBox.setFixedSize(500, 200);
    }
}

void MainWindow::onTextChanged(bool should_reparse){
    //EVENTUALLY: doing a deep comparison is terrible. Need a more efficient way to determine if the document is saved
    auto model = editor->getModel();
    const bool changed_from_save = !model->isSavedDeepComparison();
    const bool never_saved = active_file_path.isEmpty();
    const bool saveable = changed_from_save || never_saved;
    setWindowTitle(
        (changed_from_save ? "*" : "") +
        (active_file_path.isEmpty() ? NEW_SCRIPT_TITLE : QFile(active_file_path).fileName()) +
        WINDOW_TITLE_SUFFIX);

    ui->actionSave->setEnabled(saveable);

    if(should_reparse) reparse(project->getModule(model));
    const std::vector<Module*>& discovered = project->getDiscoveredFiles();
    if(!discovered.empty()){
        project_browser->addFiles(discovered);
        project->clearDiscoveredFileList();
    }
    project_browser->updateAppearance();

    if(changed_from_save) modified_files.insert(model);
    else modified_files.erase(model);
    ui->actionSave_All->setDisabled(modified_files.empty());

    ui->actionReload->setDisabled(never_saved);

    //A selection search region is invalidated by an edit
    if(search->isVisible()){
        search->updateSelection();
        editor->updateAfterHighlightChange(); //EVENTUALLY: this is poor scheduling
    }
}

void MainWindow::onModelChanged(Forscape::Typeset::Model* model) {
    const bool changed_from_save = !model->isSavedDeepComparison();
    if(changed_from_save) modified_files.insert(model);
    else modified_files.erase(model);
    ui->actionSave_All->setDisabled(modified_files.empty());
}

int seconds_to_shutdown = -1;

void MainWindow::closeEvent(QCloseEvent* event){
    while(seconds_to_shutdown != -1) QGuiApplication::processEvents();

    if(promptForUnsavedChanges("closing")){
        event->ignore();
    }else{
        preferences->close();
        QMainWindow::closeEvent(event);
        emit destroyed();
    }
}

void MainWindow::wheelEvent(QWheelEvent* event) {
    if(event->angleDelta().x() > 0) ui->actionGoBack->trigger();
    else if(event->angleDelta().x() < 0) ui->actionGoForward->trigger();
    else QWidget::wheelEvent(event);
}

bool MainWindow::promptForUnsavedChanges(const QString& action) {
    if(modified_files.empty()) return false;

    const bool multiple_files = (modified_files.size() > 1);

    size_t num_files_not_on_disk = 0;

    QList<QString> files;
    for(Forscape::Typeset::Model* model : modified_files){
        QString qpath = model->path.empty() ? "untitled" : toQString(model->path.filename());
        files.push_back(qpath);
        num_files_not_on_disk += model->notOnDisk();
    }
    files.sort();

    static constexpr int NUM_PRINT = 7;

    QString msg = files.front();
    for(int i = 1; i < std::min<int>(files.size(), NUM_PRINT); i++){
        msg += '\n';
        msg += files[i];
    }
    if(files.size() > NUM_PRINT)
        msg += "\n... and " + QString::number(files.size()-NUM_PRINT) + " more";

    QMessageBox msg_box;

    QString prompt;
    if(num_files_not_on_disk == 1){
        viewModel(*modified_files.begin(), 0);
        prompt = "Save new file before " + action + "?";
    }else if(num_files_not_on_disk > 1){
        prompt = "Discard multiple new files?";
    }else{
        prompt = "Save file";
        if(multiple_files) prompt += 's';
        prompt += " before " + action + "?";
        msg_box.setInformativeText(msg);
    }

    msg_box.setWindowTitle("Unsaved changes");
    msg_box.setText(prompt);
    auto save_btn = num_files_not_on_disk ?
                        (multiple_files ? QMessageBox::StandardButton::NoButton : QMessageBox::StandardButton::Save) :
                        (multiple_files ? QMessageBox::SaveAll : QMessageBox::Save);
    msg_box.setStandardButtons(save_btn | QMessageBox::Discard | QMessageBox::Cancel);
    msg_box.setDefaultButton(save_btn);
    msg_box.setEscapeButton(QMessageBox::Cancel);
    msg_box.setIcon(QMessageBox::Icon::Question);

    switch (msg_box.exec()) {
        case QMessageBox::Save:
            if(num_files_not_on_disk) return !savePrompt();
            else return !on_actionSave_All_triggered();
        case QMessageBox::SaveAll:
            return !on_actionSave_All_triggered();
        case QMessageBox::Discard: return false;
        case QMessageBox::Cancel: return true;
    }

    assert(false);
    return true;
}

void MainWindow::on_actionShow_action_toolbar_toggled(bool show){
    action_toolbar->setVisible(show);
}

void MainWindow::on_actionShow_typesetting_toolbar_toggled(bool show){
    math_toolbar->setVisible(show);
}

void MainWindow::on_actionShow_project_browser_toggled(bool show){
    if(program_control_of_hsplitter) return;
    else if(show) setHSplitterDefaultWidth();
    else hideProjectBrowser();
}

void MainWindow::on_actionShow_output_pane_toggled(bool show){
    if(program_control_of_vsplitter) return;
    else if(show) setVSplitterDefaultHeight();
    else hideOutputPane();
}

void MainWindow::checkForChanges(){
    if(active_file_path.isEmpty()) return;

    Forscape::Typeset::Model* model = editor->getModel();
    //last_write_time takes on the order of ~10us, so probably okay to run in main GUI thread every ~0.5s
    const std::filesystem::file_time_type modified_time = std::filesystem::last_write_time(model->path);
    if(modified_time <= model->write_time) return;
    model->write_time = modified_time;

    QMessageBox::StandardButton reply = QMessageBox::question(this,
        "File modified externally",
        "This file has been modified externally.\nWould you like to reload it?",
        QMessageBox::Yes|QMessageBox::No
    );

    if(reply == QMessageBox::Yes) on_actionReload_triggered();
    else onTextChanged();
}

void MainWindow::on_actionPreferences_triggered(){
    preferences->show();
    preferences->raise();  // for MacOS
    preferences->activateWindow(); // for Windows
}

void MainWindow::onColourChanged(){
    QPalette p = QGuiApplication::palette();
    p.setColor(QPalette::Text, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_TEXT));
    p.setColor(QPalette::WindowText, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_TEXT));
    p.setColor(QPalette::PlaceholderText, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_TEXT));
    p.setColor(QPalette::Dark, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_TEXT));
    p.setColor(QPalette::Highlight, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_SELECTION));
    p.setColor(QPalette::HighlightedText, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_SELECTEDTEXT));
    p.setColor(QPalette::Window, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    p.setColor(QPalette::Button, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    p.setColor(QPalette::Base, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_BACKGROUND));
    p.setColor(QPalette::Light, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LIGHT));
    p.setColor(QPalette::Link, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINK));
    p.setColor(QPalette::LinkVisited, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINK));
    setPalette(p);
    ui->menubar->setPalette(QGuiApplication::palette()); //Reset the menubar palette

    //Set colours which should not affect filebar
    p.setColor(QPalette::ButtonText, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_TEXT));
    //p.setColor(QPalette::Mid, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    //p.setColor(QPalette::Midlight, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    //p.setColor(QPalette::Shadow, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    //p.setColor(QPalette::AlternateBase, Forscape::Typeset::getColour(Forscape::Typeset::COLOUR_LINEBOXFILL));
    tab_widget->setPalette(p);
    action_toolbar->setPalette(p);
    math_toolbar->setPalette(p);
    //preferences->setPalette(p); //EVENTUALLY: get themes to work with popup windows

    editor->updateBackgroundColour();
    console->updateBackgroundColour();

    //EVENTUALLY: a bit hacky, but auto drawing the background from QPalette is much faster than manual
    for(Forscape::Typeset::View* view : Forscape::Typeset::View::all_views)
        view->updateBackgroundColour();
}

void MainWindow::on_actionGo_to_line_triggered(){
    int num_lines = static_cast<int>(editor->numLines());
    QInputDialog dialog(this);
    dialog.setWindowTitle("Go to line...");
    dialog.setLabelText("Line: (max " + QString::number(num_lines) + ")");
    dialog.setIntRange(1, num_lines);
    dialog.setIntValue(static_cast<int>(editor->currentLine()+1));
    dialog.setIntStep(1);
    QSpinBox* spinbox = dialog.findChild<QSpinBox*>();
    dialog.setWindowFlags(dialog.windowFlags() & ~Qt::WindowContextHelpButtonHint);

    if(dialog.exec() == QDialog::Accepted)
        editor->goToLine(spinbox->value() - 1);
}

void MainWindow::onSplitterResize(int pos, int) {
    program_control_of_hsplitter = true;
    ui->actionShow_project_browser->setChecked(pos != 0);
    program_control_of_hsplitter = false;
}

void MainWindow::onVSplitterResize(int pos, int) {
    program_control_of_vsplitter = true;
    ui->actionShow_output_pane->setChecked(vertical_splitter->sizes().at(1) != 0);
    program_control_of_vsplitter = false;
}

void MainWindow::setHSplitterDefaultWidth() {
    horizontal_splitter->setSizes({FILE_BROWSER_WIDTH, width()-FILE_BROWSER_WIDTH});
    ui->actionShow_project_browser->setChecked(true);
}

void MainWindow::setVSplitterDefaultHeight() {
    const int h = vertical_splitter->height();
    const int console_height = h/3;
    vertical_splitter->setSizes({h-console_height, console_height});
    ui->actionShow_output_pane->setChecked(true);
}

void MainWindow::on_actionGoBack_triggered() {
    assert(viewing_index > 0);
    const JumpPoint& jump_point = viewing_chain[--viewing_index];
    setEditorToModelAndLine(jump_point.model, jump_point.line);
    updateViewJumpPointElements();
}

void MainWindow::on_actionGoForward_triggered() {
    assert(viewing_index < viewing_chain.size()-1);
    const JumpPoint& jump_point = viewing_chain[++viewing_index];
    setEditorToModelAndLine(jump_point.model, jump_point.line);
    updateViewJumpPointElements();
}

void MainWindow::viewModel(Forscape::Typeset::Model* model, size_t line) {
    viewing_chain.erase(viewing_chain.begin() + viewing_index, viewing_chain.end());
    viewing_chain.push_back(JumpPoint(editor->getModel(), editor->currentLine()));
    viewing_chain.push_back(JumpPoint(model, line));
    viewing_index = viewing_chain.size()-1;
    setEditorToModelAndLine(model, line);
    updateViewJumpPointElements();
    project_browser->updateAppearance();
    editor->setFocus();
}

void MainWindow::viewModel(Forscape::Typeset::Model* model) {
    if(model != editor->getModel()) viewModel(model, 0);
}

void MainWindow::viewSelection(const Forscape::Typeset::Selection& sel) {
    viewModel(sel.getModel(), sel.left.getLine()->id);
    editor->getController() = sel;
}

bool MainWindow::on_actionSave_All_triggered() {
    static std::vector<Forscape::Typeset::Model*> failed;

    for(Forscape::Typeset::Model* model : modified_files){
        bool success = saveAs(toQString(model->path), model);
        if(!success) failed.push_back(model);
    }

    modified_files.clear();

    bool success = failed.empty();
    for(Forscape::Typeset::Model* model : failed)
        modified_files.insert(model);
    failed.clear();

    onTextChanged();

    return success;
}

void MainWindow::on_actionReload_triggered() {
    Forscape::Typeset::Model* model = editor->getModel();
    assert(!model->path.empty());
    std::ifstream in(model->path);
    if(!in.is_open()){
        QMessageBox messageBox;
        QString str = toQString(model->path);
        messageBox.critical(nullptr, "Error", "Could not open \"" + str + "\" to read.");
        messageBox.setFixedSize(500,200);
        return;
    }

    std::stringstream buffer;
    buffer << in.rdbuf();

    std::string src = buffer.str();
    src.erase( std::remove(src.begin(), src.end(), '\r'), src.end() );

    if(isIllFormedUtf8(src)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "\"" + toQString(model->path) + "\" is not UTF-8 encoded.");
        messageBox.setFixedSize(500,200);
        return;
    }

    if(!Forscape::isValidSerial(src)){
        QMessageBox messageBox;
        messageBox.critical(nullptr, "Error", "\"" + toQString(model->path) + "\" does not conform to Forscape encoding.\n"
            "This is caused by corruption, or erroneous typesetting specifiers.");
        messageBox.setFixedSize(500,200);
        return;
    }

    Forscape::Typeset::Controller& controller = editor->getController();
    controller.selectAll();
    controller.insertSerial(src);
    //EVENTUALLY: leave the controller at the same place as before, if possible
    model->resetUndoRedo();

    reparse(project->getModule(model));
    editor->fullUpdate();
}

void MainWindow::onForcedExit() {
    if(!modified_files.empty()){
        seconds_to_shutdown = 20;
        shutdown_timer.start(1000);
    }
}

void MainWindow::updateDuringForcedExit() {
    if(QGuiApplication::focusWindow() != nullptr){
        shutdown_timer.stop();
        seconds_to_shutdown = -1;
        onTextChanged(); //Need to reset the window title
        return;
    }

    //EVENTUALLY: this doesn't dynamically update. Other apps can dynamically update this.
    setWindowTitle("Unsaved changes, automatically save and close in " +
                   QString::number(seconds_to_shutdown) + " seconds");
    seconds_to_shutdown--;

    if(seconds_to_shutdown == 0) {
        if(on_actionSave_All_triggered()){ //EVENTUALLY: this isn't possible for previously unsaved files
            seconds_to_shutdown = -1;
            close();
        }else{
            exit(0); //EVENTUALLY: should probably do something better here
        }
    }
}

void MainWindow::on_actionClearRecentProjects_triggered() {
    recent_projects.clear();
    if(!project_path.isEmpty()) recent_projects.push_back(project_path);
    ui->menuRecent_Projects->clear();
    ui->menuRecent_Projects->setEnabled(false);
}

void MainWindow::openRecent(QAction* action) {
    QString path = action->data().toString();
    openProject(path);
}

void MainWindow::loadRecentProjects() {
    connect(ui->menuRecent_Projects, SIGNAL(triggered(QAction*)), this, SLOT(openRecent(QAction*)));
    if(!settings.contains(RECENT_PROJECTS)) return;
    recent_projects = settings.value(RECENT_PROJECTS).toStringList();
    updateRecentProjectsFromList();
}

void MainWindow::updateRecentProjectsFromList() {
    ui->menuRecent_Projects->clear();
    if(recent_projects.size() < 2){
        ui->menuRecent_Projects->setDisabled(true);
        return;
    }

    size_t entries = 0;
    for(int i = 1; i < recent_projects.size(); i++){
        const QString& recent_project = recent_projects[i];
        if(QFileInfo::exists(recent_project)){
            QFileInfo info(recent_project);
            QAction* open_action = new QAction(info.fileName());
            open_action->setData(recent_project);
            open_action->setToolTip(recent_project);  //EVENTUALLY: parse a project description in the tooltip also
            ui->menuRecent_Projects->addAction(open_action);

            if(++entries == MAX_DISPLAYED_RECENT_PROJECTS) break;
        }
    }

    ui->menuRecent_Projects->addSeparator();
    ui->menuRecent_Projects->addAction(ui->actionClearRecentProjects);
    ui->menuRecent_Projects->setEnabled(true);
}

void MainWindow::updateRecentProjectsFromCurrent() {
    if(project_path.isEmpty()) return;
    if(recent_projects.empty()) recent_projects.push_back(project_path);

    if(recent_projects.front() != project_path){
        recent_projects.removeOne(project_path);
        recent_projects.push_front(project_path);
        if(recent_projects.size() > MAX_STORED_RECENT_PROJECTS) recent_projects.pop_back();
        updateRecentProjectsFromList();
    }
}

void MainWindow::focusSearchResults() {
    search_report->setFocus();
    if(!ui->actionShow_output_pane->isChecked()) on_actionShow_output_pane_toggled(true);
    tab_widget->setCurrentWidget(search_report);
}

void MainWindow::reparse(Module* module){
    stop();
    is_compiled = false;
    project->reparse({module});
    if(action_auto_update->isChecked()) run();
}

void MainWindow::onProgramFinish() {
    run_state = RunState::Idle;
    updateRunUiState();
}

void MainWindow::onProgramStopped() {
    console->appendSerial(console->getModel()->empty()
        ? "Script terminated by user"
        : "\nScript terminated by user");
    console->updateWithoutSignal();
    onProgramFinish();
}

void MainWindow::updateRunUiState() {
    const bool active = (run_state != RunState::Idle);
    action_run->setText(active ? "Ũ" : "ŧ");
    action_run->setToolTip(active ? tr("Stop script   Ctrl+Shift+R") : tr("Run script   Ctrl+R"));
    ui->actionRun->setEnabled(!active);
    ui->actionStop->setEnabled(active);
}

void MainWindow::printToConsole(const std::string* str) {
    console->appendSerial(*str);
    console->updateWithoutSignal();
    delete str;

    const auto console_index = tab_widget->indexOf(console);
    if(tab_widget->currentIndex() == console_index) return;
    tab_widget->setTabIcon(console_index, QIcon::fromTheme("dialog-information"));
}

void MainWindow::updateCompilerTab() {
    // EVENTUALLY: convenient list of errors and warnings
    // const auto compiler_index = tab_widget->indexOf(compiler_report);
    // if(tab_widget->currentIndex() == compiler_index) return;
    // tab_widget->setTabIcon(compiler_index, QIcon::fromTheme("dialog-error"));
    // tab_widget->setTabIcon(compiler_index, QIcon::fromTheme("mail-mark-important"));
}

static bool wasMaximimised;

void MainWindow::exitFullScreen() {
    if(wasMaximimised){
        showMaximized();
    }else{
        showNormal();
    }
}

void MainWindow::toggleFullScreen() {
    if(!isFullScreen()){
        wasMaximimised = isMaximized();
        showFullScreen();
    }else{
        exitFullScreen();
    }
}

void MainWindow::on_actionGo_to_main_file_triggered() {
    Forscape::Typeset::Model* entry_point = &project->entryPoint().source_file_document;
    if(entry_point != editor->getModel()) viewModel(entry_point, 0);
}

void MainWindow::on_actionFull_Screen_triggered() {
    toggleFullScreen();
}


void MainWindow::on_actionToggle_line_comment_triggered() {
    editor->comment();
    editor->updateModel();
    onTextChanged();
}

void MainWindow::onFindAllRequested(std::string str) {
    focusSearchResults();
    Module* module = project->getModule(editor->getModel());
    search_report->search(*module, str, search->caseSensitiveActive(), search->wholeWordActive());
}

void MainWindow::onFindInProjectRequested(std::string str) {
    focusSearchResults();
    search_report->search(str, search->caseSensitiveActive(), search->wholeWordActive());
}
