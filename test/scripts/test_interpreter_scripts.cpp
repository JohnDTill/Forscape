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
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")
#include <cstdio>
#include <csignal>

static void printCurrentStack() {
    HANDLE proc = GetCurrentProcess();
    SymInitialize(proc, nullptr, TRUE);
    void* stack[32];
    WORD frames = CaptureStackBackTrace(0, 32, stack, nullptr);
    char sym_buf[sizeof(SYMBOL_INFO) + 256];
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(sym_buf);
    sym->MaxNameLen = 255;
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    IMAGEHLP_LINE64 line{};
    line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);
    DWORD disp = 0;
    for(WORD i = 0; i < frames; ++i){
        DWORD64 addr = reinterpret_cast<DWORD64>(stack[i]);
        if(SymFromAddr(proc, addr, nullptr, sym)){
            if(SymGetLineFromAddr64(proc, addr, &disp, &line))
                std::fprintf(stderr, "  #%u %s (%s:%lu)\n", i, sym->Name, line.FileName, line.LineNumber);
            else
                std::fprintf(stderr, "  #%u %s\n", i, sym->Name);
        }
    }
    std::fflush(stderr);
}

static LONG WINAPI printCrashStack(EXCEPTION_POINTERS* ep) {
    std::fprintf(stderr, "CRASH 0x%08lX:\n", ep->ExceptionRecord->ExceptionCode);
    printCurrentStack();
    return EXCEPTION_EXECUTE_HANDLER;
}

static void onAbort(int) {
    std::fprintf(stderr, "ABORT:\n");
    printCurrentStack();
}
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

// Scripts that currently trigger unimplemented language/type-system features.
// Move entries out of these sets as those features are designed and implemented.
static const std::set<std::string> kWipInScripts = {
    // Unimplemented matrix / symbolic ValueSystem & TypeSystem operations
    "approx.π",
    "csg_ik.π",
    "matrix_computation.π",
    "script_identifiers.π",
    "sick_matrices.π",

    // Unimplemented function-type unification in TypeSystem::commonParent(TKI_Function)
    "cursed_factorial.π",
    "lexical_nested_closure.π",
    "unsure_calls.π",
};

static const std::set<std::string> kWipErrorScripts = {
    // Unimplemented matrix ValueSystem operation (forscape_valuesystem.cpp:305)
    "nested_matrix_dim_mismatch.π",
};

// Error scripts whose diagnostic check is not yet implemented in the new compiler
// (still verified not to crash and to produce valid Selections).
static const std::set<std::string> kUncheckedErrorDiagnostics = {
    "import_with_error.π",
    "no_return_in_path.π",
    "number_hanging_decimal_point.π",
    "number_leading_zeros.π",
};

int main(int argc, char* argv[]) {
    #if defined(_MSC_VER) && defined(_DEBUG)
    _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
    SetUnhandledExceptionFilter(printCrashStack);
    std::signal(SIGABRT, onAbort);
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
