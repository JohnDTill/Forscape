#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <forscape_common.h>
#include <filesystem>
#include <QMainWindow>
#include <QSettings>
#include <QTimer>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MathToolbar;
class Plot;
class Preferences;
class SearchDialog;
class TreeReportWidget;
class QGroupBox;
class QSplitter;
class Splitter;

class ProjectBrowser;

namespace Forscape{
class Project;

namespace Typeset {
class Console;
class Editor;
class Model;
}
}

class MainWindow : public QMainWindow{
    Q_OBJECT

public:
    MainWindow(QWidget* parent = nullptr);
    virtual ~MainWindow();
    Forscape::Module& viewedModule() const noexcept;
    void openProject(QString path);
    void removeModule(Forscape::Module* module) noexcept;
    QSettings settings;
    Forscape::Typeset::Editor* editor;
    Forscape::Project* project;

public slots:
    void viewModel(Forscape::Typeset::Model* model, size_t line);
    void viewModel(Forscape::Typeset::Model* model);
    void on_actionNew_triggered();
    void hideProjectBrowser() noexcept;
    void hideOutputPane() noexcept;
    void onCodeModelGoToFile() noexcept;
    void onCodeModelFileUsages() noexcept;
    void onCodeModelRenameFile() noexcept;
    void onCodeModelGoToDefinition() noexcept;
    void onCodeModelFindUsages() noexcept;
    void onCodeModelRenameVariable() noexcept;
    void onCodeModelFixitTransposeT();
    void onCodeModelFixitLeadingDecimal();
    void onCodeModelShadowedVarGoto();
    void onCodeModelShadowingVarGoto();
    void onModuleDotView();
    void onProgramDotView();
    void onFileNameChange();
    void onModuleAboutToBeDeleted(Forscape::Module& module);

private:
    SearchDialog* search;
    Ui::MainWindow* ui;
    QTabWidget* tab_widget;
    Forscape::Typeset::Console* console;
    TreeReportWidget* search_report;
    TreeReportWidget* compiler_report;
    MathToolbar* math_toolbar;
    QToolBar* action_toolbar;
    QAction* action_run;
    QAction* action_auto_update;
    ProjectBrowser* project_browser;
    Splitter* horizontal_splitter;
    Splitter* vertical_splitter;
    Preferences* preferences;
    Plot* active_plot = nullptr;
    QString project_path;
    QString active_file_path;
    QTimer shutdown_timer;
    bool editor_had_focus;
    QAction* file_back;
    QAction* file_next;
    void loadGeometry();
    void resizeHackToFixScrollbars();
    void updateViewJumpPointElements();
    void resetViewJumpPointElements();

    struct JumpPoint {
        Forscape::Typeset::Model* model;
        size_t line;

        JumpPoint() noexcept = default;
        JumpPoint(Forscape::Typeset::Model* model, size_t line) noexcept :
            model(model), line(line){}

        bool operator==(const JumpPoint& other) const noexcept {
            return model == other.model && line == other.line;
        }
    };
    std::vector<JumpPoint> viewing_chain;
    size_t viewing_index = 0;

private slots:
    void onRunOrStopTriggered();
    void run();
    void stop(bool report_to_console = false);
    void onKeyboardNew();
    void on_actionNew_Project_triggered();
    void on_actionOpen_triggered();
    bool on_actionSave_triggered();
    void on_actionSave_As_triggered();
    void on_actionExit_triggered();
    void on_actionFind_Replace_triggered();
    void on_actionFind_all_triggered();
    void on_actionReplace_triggered();
    void on_actionUndo_triggered();
    void on_actionRedo_triggered();
    void on_actionCut_triggered();
    void on_actionCopy_triggered();
    void on_actionPaste_triggered();
    void on_actionDelete_triggered();
    void on_actionSelect_all_triggered();
    void on_actionRun_triggered();
    void on_actionStop_triggered();
    void on_actionZoom_in_triggered();
    void on_actionZoom_out_triggered();
    void on_actionReset_zoom_triggered();
    void on_actionShow_line_numbers_toggled(bool checked);
    void insertFlatText(const QString& str);
    void insertSerial(const QString& str);
    void insertSerialSelection(const QString& A, const QString& B);
    void insertSettings();
    void on_actionPNG_triggered();
    void on_actionSVG_Image_triggered();
    void on_actionTeX_triggered();
    void on_actionUnicode_triggered();
    void onTextChanged(bool reparse = true);
    void onModelChanged(Forscape::Typeset::Model* model);
    void on_actionShow_action_toolbar_toggled(bool show);
    void on_actionShow_typesetting_toolbar_toggled(bool show);
    void on_actionShow_project_browser_toggled(bool show);
    void on_actionShow_output_pane_toggled(bool show);
    void checkForChanges();
    void on_actionPreferences_triggered();
    void onColourChanged();
    void on_actionGo_to_line_triggered();
    void onSplitterResize(int pos, int index);
    void onVSplitterResize(int pos, int index);
    void setHSplitterDefaultWidth();
    void setVSplitterDefaultHeight();
    void on_actionGoBack_triggered();
    void on_actionGoForward_triggered();
    void viewSelection(const Forscape::Typeset::Selection& sel);
    bool on_actionSave_All_triggered();
    void on_actionReload_triggered();
    void onForcedExit();
    void updateDuringForcedExit();
    void on_actionClearRecentProjects_triggered();
    void openRecent(QAction* action);
    void on_actionGo_to_main_file_triggered();
    void exitFullScreen();
    void toggleFullScreen();
    void on_actionFull_Screen_triggered();
    void on_actionToggle_line_comment_triggered();
    void onFindAllRequested(std::string str);
    void onFindInProjectRequested(std::string str);
    void onReplaceInProjectRequested(std::string search_str, std::string replace_str);
    void pollForWorkerThreadMessages();
    void onTabChanged(int index);

protected:
    virtual void closeEvent(QCloseEvent* event) override;
    virtual void wheelEvent(QWheelEvent* event) override;

private:
    bool promptForUnsavedChanges(const QString& action);
    bool savePrompt();
    bool saveAs(QString name);
    bool saveAs(QString path, Forscape::Typeset::Model* model);
    bool saveAsDisk(QString path, Forscape::Typeset::Model* model);
    void saveAsUpdate(QString path, Forscape::Typeset::Model* model);
    QString getLastDir();
    void setEditorToModelAndLine(Forscape::Typeset::Model* model, size_t line);
    void loadRecentProjects();
    void updateRecentProjectsFromList();
    void updateRecentProjectsFromCurrent();
    void focusSearchResults();
    void reparse(Forscape::Module* module);
    void startProgramExecution();
    void onProgramFinish();
    void onProgramStopped();
    void updateRunUiState();
    void printToConsole(const std::string* str);
    void updateCompilerTab();

    FORSCAPE_UNORDERED_SET<Forscape::Typeset::Model*> modified_files;
    QStringList recent_projects;
    static constexpr int MAX_DISPLAYED_RECENT_PROJECTS = 20;
    static constexpr int MAX_STORED_RECENT_PROJECTS = 50;

    enum class RunState {
        Idle,
        PendingRun,
        Running,
    };

    bool is_compiled = false;
    RunState run_state = RunState::Idle;
};
#endif // MAINWINDOW_H
