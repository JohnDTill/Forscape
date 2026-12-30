#include <catch2/catch_test_macros.hpp>

#include "forscape_message.h"
#include "forscape_module.h"
#include "forscape_project.h"
#include "typeset_editor.h"
#include "typeset_model.h"
#include "typeset_recommender.h"
#include "typeset_tooltip.h"

#include <QAction>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMenu>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <thread>

using namespace Forscape;

static std::filesystem::path utf8Path(std::string_view p) {
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(p.data()),
        reinterpret_cast<const char8_t*>(p.data() + p.size()));
}

static std::string readFileText(const std::filesystem::path& p) {
    std::ifstream in(p);
    REQUIRE(in.is_open());
    std::stringstream ss;
    ss << in.rdbuf();
    std::string out = ss.str();
    out.erase(std::remove(out.begin(), out.end(), '\r'), out.end());
    return out;
}

static void waitForCompile(Project& project) {
    Message msg;
    for(int i = 0; i < 500; ++i){
        while(project.getThreadMessage(msg)){
            if(msg.type == MT_CompilationCompleted) return;
        }
        if(i < 100) std::this_thread::yield();
        else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

static void sendKey(Typeset::Editor& editor, Qt::Key key, Qt::KeyboardModifiers mods = Qt::NoModifier, const QString& text = "", bool process_events = true) {
    QKeyEvent ev(QEvent::KeyPress, key, mods, text);
    QCoreApplication::sendEvent(&editor, &ev);
    if(process_events) QCoreApplication::processEvents();
}

struct TestEditor : Typeset::Editor {
    using Typeset::Editor::Editor;
    using Typeset::Editor::populateContextMenuFromModel;
    using Typeset::Editor::resolveHoverStub;
};

static void checkHighlighting(Typeset::Editor& editor, Typeset::Model* m) {
    editor.setModel(m);
    Typeset::Controller& controller = editor.getController();
    controller.moveToEndOfDocument();
    sendKey(editor, Qt::Key_Left);
    CHECK(editor.highlighted_words.empty());

    sendKey(editor, Qt::Key_Left);
    CHECK(editor.highlighted_words.size() == 2);
    if(!editor.highlighted_words.empty())
        CHECK(editor.highlighted_words.front().str() == "helloWorld");

    sendKey(editor, Qt::Key_Home);
    CHECK(editor.highlighted_words.size() == 2);
    if(!editor.highlighted_words.empty())
        CHECK(editor.highlighted_words.front().str() == "helloWorld");
}

static void checkHover(TestEditor& editor, Typeset::Model* m) {
    editor.setModel(m);
    Typeset::Controller& controller = editor.getController();
    controller.moveToEndOfDocument();
    sendKey(editor, Qt::Key_Home);

    const Typeset::Marker& anchor = controller.getAnchor();
    editor.hovered_words.clear();
    editor.project.getModule(m)->resolveTooltip(QPoint(0, 0), anchor.cacheIndices().second, &editor);
    CHECK(editor.hovered_words.size() == 2);
    if(!editor.hovered_words.empty())
        CHECK(editor.hovered_words.front().str() == "helloWorld");
    Typeset::Tooltip::hideText();
}

TEST_CASE("IDE symbol highlighting and hover tooltips work across imported modules", "[ide][highlighting]") {
    const auto path = utf8Path(BASE_TEST_DIR "/interpreter_scripts/in/hello_world_from.π");
    const std::string src = readFileText(path);

    Typeset::Model* input = Typeset::Model::fromSerial(src);
    input->path = std::filesystem::canonical(path);
    input->updateLayout();

    Project project;
    project.openProject(*input);
    waitForCompile(project);

    const auto& all_mods = project.allModules();
    REQUIRE(all_mods.size() == 2);
    Typeset::Model* imported_model = nullptr;
    for(Module* mod : all_mods){
        if(&mod->source_file_document != input){
            imported_model = &mod->source_file_document;
            break;
        }
    }
    REQUIRE(imported_model != nullptr);
    imported_model->updateLayout();

    QAction show_line_numbers;
    show_line_numbers.setCheckable(true);
    show_line_numbers.setChecked(true);
    TestEditor editor(project, &show_line_numbers);

    checkHighlighting(editor, input);
    checkHighlighting(editor, imported_model);
    checkHover(editor, input);
    checkHover(editor, imported_model);

    project.clear();
    delete input;
}

TEST_CASE("IDE autocomplete suggestions work for local variables, files, and module members", "[ide][suggestions]") {
    QAction show_line_numbers;
    show_line_numbers.setCheckable(true);
    show_line_numbers.setChecked(true);

    // 1. Local variable + keyword pool
    {
        Typeset::Model* input = Typeset::Model::fromSerial(
            "who = 1\n"
            "what = 2\n"
            "when = 3\n"
            "why = 4\n"
            "how = 5\n"
            "wh");
        input->updateLayout();

        Project project;
        project.openProject(*input);
        waitForCompile(project);

        TestEditor editor(project, &show_line_numbers);
        editor.setModel(input);
        editor.getController().moveToEndOfDocument();

        Module* mod = project.getModule(input);
        REQUIRE(mod != nullptr);

        std::vector<std::string> pool;
        Typeset::Marker end_m = editor.getController().getAnchor();
        Typeset::Selection phrase(end_m, end_m);
        const AutocompleteCategory cat = mod->getAutocompletePool(pool, end_m, phrase, true);
        CHECK(cat == AutocompleteDefault);
        for(const char* name : {"who", "what", "when", "why", "how"}){
            CHECK(std::find(pool.begin(), pool.end(), name) != pool.end());
        }

        // Also exercise the full Recommender popup path
        Typeset::Recommender::recommend(&editor, mod, false);
        QCoreApplication::processEvents();

        project.clear();
        delete input;
    }

    // 2. Import file-path suggestions
    {
        const auto mocked_file = std::filesystem::canonical(
            utf8Path(BASE_TEST_DIR "/interpreter_scripts/in/hello_world.π"));
        Typeset::Model* input = Typeset::Model::fromSerial("import ");
        input->path = mocked_file;
        input->updateLayout();

        Project project;
        project.openProject(*input);
        waitForCompile(project);

        TestEditor editor(project, &show_line_numbers);
        editor.setModel(input);
        editor.getController().moveToEndOfDocument();

        Module* mod = project.getModule(input);
        REQUIRE(mod != nullptr);

        std::vector<std::string> pool;
        Typeset::Marker end_m = editor.getController().getAnchor();
        Typeset::Selection phrase(end_m, end_m);
        const AutocompleteCategory cat = mod->getAutocompletePool(pool, end_m, phrase, true);
        CHECK(cat == AutocompleteFile);
        CHECK(std::find(pool.begin(), pool.end(), "fibonacci.π") != pool.end());
        CHECK(std::find(pool.begin(), pool.end(), "hello_world.π") == pool.end());

        Typeset::Recommender::recommend(&editor, mod, true);
        QCoreApplication::processEvents();

        project.clear();
        delete input;
    }

    // 3. Imported module member suggestions
    {
        const auto mocked_file = std::filesystem::canonical(
            utf8Path(BASE_TEST_DIR "/interpreter_scripts/in/hello_world.π"));
        Typeset::Model* input = Typeset::Model::fromSerial(
            "import bob_closure_a.π as module\n"
            "module.");
        input->path = mocked_file;
        input->updateLayout();

        Project project;
        project.openProject(*input);
        waitForCompile(project);

        TestEditor editor(project, &show_line_numbers);
        editor.setModel(input);
        editor.getController().moveToEndOfDocument();

        Module* mod = project.getModule(input);
        REQUIRE(mod != nullptr);

        std::vector<std::string> pool;
        Typeset::Marker end_m = editor.getController().getAnchor();
        Typeset::Selection phrase(end_m, end_m);
        const AutocompleteCategory cat = mod->getAutocompletePool(pool, end_m, phrase, true);
        CHECK(cat == AutocompleteDefault);
        CHECK(std::find(pool.begin(), pool.end(), "bagel") != pool.end());
        CHECK(std::find(pool.begin(), pool.end(), "doughnut") != pool.end());
        CHECK(std::find(pool.begin(), pool.end(), "makeClosure") != pool.end());

        Typeset::Recommender::recommend(&editor, mod, true);
        QCoreApplication::processEvents();

        project.clear();
        delete input;
    }
}

static void stressTestModel(TestEditor& editor, Typeset::Model* m) {
    m->updateLayout();
    editor.setModel(m);
    Typeset::Controller& controller = editor.getController();

    static constexpr size_t MAX_WALK = 20000;
    size_t steps = 0;
    controller.moveToStartOfDocument();
    while(!controller.atEnd()){
        REQUIRE(++steps < MAX_WALK);
        sendKey(editor, Qt::Key_Right, Qt::NoModifier, "", false);
    }
    steps = 0;
    while(!controller.atStart()){
        REQUIRE(++steps < MAX_WALK);
        sendKey(editor, Qt::Key_Left, Qt::NoModifier, "", false);
    }
    steps = 0;
    while(!controller.atEnd()){
        REQUIRE(++steps < MAX_WALK);
        sendKey(editor, Qt::Key_Right, Qt::ShiftModifier, "", false);
    }
    controller.deselect();
    steps = 0;
    while(!controller.atStart()){
        REQUIRE(++steps < MAX_WALK);
        sendKey(editor, Qt::Key_Left, Qt::ShiftModifier, "", false);
    }
    controller.deselect();

    Module* mod = editor.project.getModule(m);
    steps = 0;
    size_t last_token = NONE;
    while(!controller.atEnd()){
        REQUIRE(++steps < MAX_WALK);
        const Typeset::Marker& anchor = controller.getAnchor();
        const auto indices = anchor.cacheIndices();
        if(indices.second != last_token){
            last_token = indices.second;
            editor.resolveHoverStub(anchor.x() + 1.0, anchor.y() + 1.0);
            if(mod != nullptr && indices.second != NONE)
                mod->resolveTooltip(QPoint(0, 0), indices.second, &editor);
            QMenu menu;
            editor.populateContextMenuFromModel(menu, anchor.x() + 1.0, anchor.y() + 1.0);
        }
        sendKey(editor, Qt::Key_Right, Qt::NoModifier, "", false);
    }
    Typeset::Tooltip::hideText();

    controller.moveToStartOfDocument();
    static constexpr size_t MAX_EDIT_STEPS = 20;
    size_t n_commands = 0;
    while(!controller.atEnd() && n_commands < MAX_EDIT_STEPS){
        n_commands++;
        sendKey(editor, Qt::Key_Delete, Qt::NoModifier, "", false);
    }
    QCoreApplication::processEvents();
    for(size_t i = 0; i < n_commands; i++) editor.undo();
    QCoreApplication::processEvents();
    for(size_t i = 0; i < 5 && i < n_commands; i++) editor.redo();
    QCoreApplication::processEvents();
    controller.moveToEndOfDocument();
    size_t n_back = 0;
    while(!controller.atStart() && n_back < MAX_EDIT_STEPS){
        n_back++;
        sendKey(editor, Qt::Key_Backspace, Qt::NoModifier, "", false);
    }
    QCoreApplication::processEvents();
}

TEST_CASE("IDE interaction stress test does not crash on any script", "[ide][stress]") {
    QAction show_line_numbers;
    show_line_numbers.setCheckable(true);
    show_line_numbers.setChecked(true);

    auto runDir = [&](std::string_view dir_str) {
        std::vector<std::filesystem::path> files;
        for(const auto& entry : std::filesystem::directory_iterator(utf8Path(dir_str))){
            if(entry.is_regular_file()) files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());

        for(const auto& path : files){
            const auto u8 = path.filename().u8string();
            const std::string name(reinterpret_cast<const char*>(u8.data()), u8.size());
            CAPTURE(name);

            Typeset::Model* input = Typeset::Model::fromSerial(readFileText(path));
            input->path = std::filesystem::canonical(path);
            input->updateLayout();

            Project project;
            project.openProject(*input);
            waitForCompile(project);

            TestEditor editor(project, &show_line_numbers);
            stressTestModel(editor, input);

            project.clear();
            delete input;
        }
    };

    runDir(BASE_TEST_DIR "/interpreter_scripts/in");
    runDir(BASE_TEST_DIR "/interpreter_scripts/errors");
    SUCCEED();
}
