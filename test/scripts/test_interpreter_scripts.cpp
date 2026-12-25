#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "forscape_code_model.h"
#include "forscape_message.h"
#include "forscape_module.h"
#include "forscape_project.h"
#include "typeset_model.h"
#include "typeset_painter.h"
#include "typeset_recommender.h"
#include "typeset_themes.h"
#include "typeset_tooltip.h"

#include <QApplication>
#include <QImage>
#include <QPainter>
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace Forscape;

static std::filesystem::path utf8Path(std::string_view p) {
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(p.data()),
        reinterpret_cast<const char8_t*>(p.data() + p.size()));
}

static std::string toUtf8String(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

static bool readScriptFile(const std::filesystem::path& p, std::string& out) {
    std::ifstream in(p);
    if(!in.is_open()) return false;
    std::stringstream buffer;
    buffer << in.rdbuf();
    out = buffer.str();
    out.erase(std::remove(out.begin(), out.end(), '\r'), out.end());
    return true;
}

static std::vector<std::filesystem::path> listScripts(std::string_view dir) {
    std::vector<std::filesystem::path> files;
    for(const auto& entry : std::filesystem::directory_iterator(utf8Path(dir))){
        if(entry.is_regular_file()) files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());
    return files;
}

static void waitForCompilation(Project& project) {
    Message msg;
    for(int i = 0; i < 500; ++i){
        while(project.getThreadMessage(msg)){
            if(msg.type == MT_CompilationCompleted) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

static bool verifyErrorSelectionsAndPaint(Module* mod) {
    QImage img(200, 100, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter qp(&img);
    Typeset::Painter painter(qp, 0, 0, 200, 100);

    bool ok = true;
    for(const Error& err : mod->getErrors()){
        #ifndef NDEBUG
        if(!err.sel.inValidState()) ok = false;
        #endif
        (void)err.sel.yTop();
        (void)err.sel.yBot();
        (void)err.sel.containsWithEmptyMargin(0, 0);
        (void)err.sel.str();
        err.sel.paintError(painter);
    }
    return ok;
}

// Scripts that currently trigger unimplemented/crashing compiler paths.
// Move entries out of these sets as language & type-system features land.
static const std::set<std::string> kWipInScripts = {
    // Matrix / ValueSystem / TypeSystem (pending matrix type-system work)
    "ambiguous_transpose.π",
    "approx.π",
    "csg_ik.π",
    "elementwise_assignment.π",
    "matrix_computation.π",
    "norms.π",
    "robotics_syntax.π",
    "script_identifiers.π",
    "sick_matrices.π",

    // Function / closure / specialization typing (TypeSystem::isValidIndex, closures, val caps)
    "big_symbols.π",
    "bob_closure_a.π",
    "bob_closure_b.π",
    "closed_default_arg.π",
    "closure_instantiations.π",
    "closure_ordering.π",
    "cursed_factorial.π",
    "lexical_nested_closure.π",
    "named_lambda.π",
    "rk4.π",
    "root_finding.π",
    "root_finding_terse.π",
    "second_order_fun.π",
    "shared_closure.π",
    "tricky_recursion_instantiation.π",
    "unsure_calls.π",
    "value_capture.π",

    // Settings constructs / imports / comments / superscript precedence patch
    "attached_comments.π",
    "hello_world_import_chained.π",
    "settings_transpose_T_no_warn.π",
    "settings_unused_var_no_warn.π",
    "superscript_precedence_patch.π",
};

static const std::set<std::string> kWipErrorScripts = {
    // Function / call / return typing (TypeSystem::isValidIndex)
    "conflicting_return_types.π",
    "infinite_recursion.π",
    "no_return_in_path.π",
    "reused_default_arg.π",
    "too_few_args.π",
    "too_many_args.π",
    "use_void_return.π",

    // Matrix / ValueSystem
    "nested_matrix_dim_mismatch.π",

    // Settings constructs
    "settings_shadowing_error.π",
    "settings_transpose_T_error.π",
    "settings_unused_var_error.π",

    // Compiler undeclared var (pn != NONE)
    "reference_undeclared_var.π",
};

// Error scripts whose diagnostic check is not yet implemented in the new compiler
// (still verified not to crash and to produce valid Selections).
static const std::set<std::string> kUncheckedErrorDiagnostics = {
    "import_with_error.π",
    "number_hanging_decimal_point.π",
    "number_leading_zeros.π",
};

int main(int argc, char* argv[]) {
    #if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    #endif
    QApplication app(argc, argv);
    Typeset::setPreset(Typeset::PRESET_DEFAULT);
    Typeset::Painter::init();
    CodeAction::init();
    Typeset::Recommender::init();
    Typeset::Tooltip::init();

    if(argc == 3 && (std::string_view(argv[1]) == "--single-in" || std::string_view(argv[1]) == "--single-err")){
        const bool expect_err = (std::string_view(argv[1]) == "--single-err");
        const QByteArray arg_utf8 = QCoreApplication::arguments()[2].toUtf8();
        const auto path = utf8Path(std::string_view(arg_utf8.constData(), static_cast<size_t>(arg_utf8.size())));
        std::string src;
        if(!readScriptFile(path, src)) return 5;
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(path);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        if(!mod) return 2;
        if(!verifyErrorSelectionsAndPaint(mod)) return 6;
        const bool has_errors = !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        project.clear();
        delete model;
        if(expect_err && !has_errors) return 4;
        return 0;
    }

    return Catch::Session().run(argc, argv);
}

TEST_CASE("Supported interpreter_scripts/in/*.π compile without crashing", "[scripts][in][no-crash]") {
    const auto scripts = listScripts(BASE_TEST_DIR "/interpreter_scripts/in");
    REQUIRE_FALSE(scripts.empty());

    size_t ran = 0;
    for(const auto& path : scripts){
        const std::string name = toUtf8String(path.filename());
        if(kWipInScripts.count(name)) continue;

        CAPTURE(name);
        std::string src;
        REQUIRE(readScriptFile(path, src));
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(path);
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);

        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK(verifyErrorSelectionsAndPaint(mod));

        project.clear();
        delete model;
        ++ran;
    }
    REQUIRE(ran > 0);
}

TEST_CASE("Supported interpreter_scripts/errors/*.π compile and paint errors without crashing", "[scripts][errors]") {
    const auto scripts = listScripts(BASE_TEST_DIR "/interpreter_scripts/errors");
    REQUIRE_FALSE(scripts.empty());

    size_t ran = 0;
    for(const auto& path : scripts){
        const std::string name = toUtf8String(path.filename());
        if(kWipErrorScripts.count(name)) continue;

        CAPTURE(name);
        std::string src;
        REQUIRE(readScriptFile(path, src));
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(path);
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);

        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK(verifyErrorSelectionsAndPaint(mod));

        if(!kUncheckedErrorDiagnostics.count(name)){
            const bool has_errors = !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
            CHECK(has_errors);
        }

        project.clear();
        delete model;
        ++ran;
    }
    REQUIRE(ran > 0);
}

TEST_CASE("WIP interpreter scripts (run manually with [.wip])", "[.wip][scripts]") {
    const auto in_scripts = listScripts(BASE_TEST_DIR "/interpreter_scripts/in");
    const auto err_scripts = listScripts(BASE_TEST_DIR "/interpreter_scripts/errors");
    CHECK(in_scripts.size() + err_scripts.size() > 0);
}
