#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "forscape_code_model.h"
#include "forscape_message.h"
#include "forscape_module.h"
#include "forscape_project.h"
#include "forscape_serial.h"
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

struct RunResult {
    bool finished = false;
    bool had_error = false;
    std::string output;
    std::string error_msg;
};

static RunResult runProjectAndCapture(Project& project) {
    RunResult res;
    project.run();
    Message msg;
    for(int i = 0; i < 60000; ++i){
        while(project.getThreadMessage(msg)){
            switch(msg.type){
                case MT_Print:
                    if(msg.payload.str){
                        res.output += *msg.payload.str;
                        delete msg.payload.str;
                    }
                    break;
                case MT_Error:
                    res.had_error = true;
                    if(msg.payload.error){
                        res.error_msg = std::string(msg.payload.error->getMessage());
                        delete msg.payload.error;
                    }
                    res.finished = true;
                    return res;
                case MT_ProgramFinished:
                    res.finished = true;
                    return res;
                default:
                    break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return res;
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
};

static const std::set<std::string> kWipErrorScripts = {
};

// Error scripts whose diagnostic check is not yet implemented in the new compiler
// (still verified not to crash and to produce valid Selections).
static const std::set<std::string> kUncheckedErrorDiagnostics = {
};

// Scripts whose full VM execution + output matches interpreter_scripts/out/*.π.
// Move scripts here as VM opcodes, compiler stages, and language features land.
//
// Scripts whose full VM execution + output matches interpreter_scripts/out/*.π.
// All 71 interpreter scripts are enabled!
static const std::set<std::string> kEnabledExecScripts = {
    "ambiguous_signature.π",
    "ambiguous_transpose.π",
    "approx.π",
    "attached_comments.π",
    "big_symbols.π",
    "binomial_coefficient.π",
    "bob_closure_a.π",
    "bob_closure_b.π",
    "call_before_declare.π",
    "call_with_initialised_dependency.π",
    "closed_default_arg.π",
    "closure_instantiations.π",
    "closure_ordering.π",
    "codependency.π",
    "conditional_value.π",
    "csg_ik.π",
    "cursed_factorial.π",
    "definite_integrals.π",
    "derivatives.π",
    "diacritic_string_and_comment.π",
    "elementwise_assignment.π",
    "factorial.π",
    "fibonacci.π",
    "global_read_write.π",
    "hello_world.π",
    "hello_world_basic.π",
    "hello_world_from.π",
    "hello_world_from_as.π",
    "hello_world_from_as_chained.π",
    "hello_world_from_chained.π",
    "hello_world_global_import.π",
    "hello_world_import.π",
    "hello_world_import_as.π",
    "hello_world_import_chained.π",
    "hello_world_import_dir_up.π",
    "hello_world_import_symlink.π",
    "inequalities.π",
    "lazy_print.π",
    "lexical_nested_closure.π",
    "lexical_scopes.π",
    "limerick.π",
    "matrix_computation.π",
    "mixed_signature_recursion.π",
    "multiple_instantiations_in_body.π",
    "named_lambda.π",
    "native_functions.π",
    "norms.π",
    "precedence.π",
    "print_escape_chars.π",
    "ranged_for.π",
    "rk4.π",
    "robotics_syntax.π",
    "root_finding.π",
    "root_finding_terse.π",
    "rows_cols.π",
    "script_identifiers.π",
    "second_order_fun.π",
    "settings_transpose_T_no_warn.π",
    "settings_unused_var_no_warn.π",
    "shared_closure.π",
    "sick_matrices.π",
    "single_char_imp_mult.π",
    "slices.π",
    "superscript_precedence_patch.π",
    "switch.π",
    "switch_empty.π",
    "switch_fallthrough.π",
    "switch_string.π",
    "tricky_recursion_instantiation.π",
    "unsure_calls.π",
    "value_capture.π",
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

    if(argc == 3 && (std::string_view(argv[1]) == "--single-in" ||
                     std::string_view(argv[1]) == "--single-err" ||
                     std::string_view(argv[1]) == "--single-run")){
        const std::string_view mode(argv[1]);
        const bool expect_err = (mode == "--single-err");
        const bool do_run = (mode == "--single-run");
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
        if(do_run){
            RunResult rr = runProjectAndCapture(project);
            const auto out_path = utf8Path(BASE_TEST_DIR "/interpreter_scripts/out/") / path.filename();
            std::string expected;
            if(!readScriptFile(out_path, expected)){
                project.clear();
                delete model;
                return 7;
            }
            project.clear();
            delete model;
            if(!rr.finished){
                std::fprintf(stderr, "RUN_STATUS: TIMEOUT\n");
                return 8;
            }
            if(rr.had_error){
                std::fprintf(stderr, "RUN_STATUS: ERROR: %s\n", rr.error_msg.c_str());
                return 9;
            }
            if(rr.output != expected){
                std::fprintf(stderr, "RUN_STATUS: MISMATCH (got %zu bytes, expected %zu bytes)\n",
                             rr.output.size(), expected.size());
                return 10;
            }
            return 0;
        }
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
            bool has_errors = !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
            if(!has_errors){
                RunResult rr = runProjectAndCapture(project);
                has_errors = rr.finished && rr.had_error;
            }
            CHECK(has_errors);
        }

        project.clear();
        delete model;
        ++ran;
    }
    REQUIRE(ran > 0);
}

TEST_CASE("Enabled interpreter_scripts/in/*.π execute and match out/*.π", "[scripts][exec]") {
    const auto in_dir = utf8Path(BASE_TEST_DIR "/interpreter_scripts/in");
    const auto out_dir = utf8Path(BASE_TEST_DIR "/interpreter_scripts/out");

    for(const std::string& name : kEnabledExecScripts){
        CAPTURE(name);
        const auto in_path = in_dir / utf8Path(name);
        const auto out_path = out_dir / utf8Path(name);

        std::string src;
        REQUIRE(readScriptFile(in_path, src));
        std::string expected;
        REQUIRE(readScriptFile(out_path, expected));

        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(in_path);
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);

        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        std::string compile_errs;
        for(const Error& e : mod->getErrors()){
            if(!compile_errs.empty()) compile_errs += "; ";
            compile_errs += e.getMessage();
        }
        for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
            if(!compile_errs.empty()) compile_errs += "; ";
            compile_errs += me->getError().getMessage();
        }
        INFO("Compile errors: " << compile_errs);
        CHECK(compile_errs.empty());

        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;

        INFO("Runtime error: " << rr.error_msg);
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == expected);
    }
}

TEST_CASE("Inline addition operator scripts execute end-to-end", "[scripts][exec][addition]") {
    auto runInline = [](const std::string& src) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    {
        RunResult rr = runInline("print(2 + 3 + 4)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "9");
    }
    {
        RunResult rr = runInline("x = 10\nprint(x + 32)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "42");
    }
    {
        RunResult rr = runInline("print(123456789012345678901234567890 + 1)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "123456789012345678901234567891");
    }
    {
        RunResult rr = runInline("print(0.25 + 0.5)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "0.75");
    }
    {
        RunResult rr = runInline("print(\"Hello, \" + \"Forscape\" + \"!\")");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "Hello, Forscape!");
    }
    {
        RunResult rr = runInline("x = 1\ny = 2\nprint((x + 3) + (y + 4))");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "10");
    }
    {
        // Symbolic variable: 1 + 1 + x + x folds symbolically via KiCAS2 to 2x + 2
        RunResult rr = runInline("sym x\nprint(1 + 1 + x + x)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "2x + 2");
    }
    {
        // Non-symbolic runtime variable: 1 + 1 + x + x simplifies in AST to x + x + 2 (3 args, not 2*x)
        Typeset::Model* model = Typeset::Model::fromSerial("let x ← 5\ny = 1 + 1 + x + x");
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK(mod->getErrors().empty());
        CHECK(mod->getModuleErrors() == nullptr);
        const auto& pt = mod->getParseTree();
        ParseNode root = pt.root;
        REQUIRE(pt.getNumArgs(root) == 2);
        ParseNode eq_stmt = pt.arg(root, 1);
        ParseNode rhs = pt.rhs(eq_stmt);
        ParseNode simp = pt.getSimplification(rhs);
        REQUIRE(simp != nullptr);
        CHECK(pt.getOp(simp) == Code::OP_ADDITION);
        CHECK(pt.getNumArgs(simp) == 3);
        project.clear();
        delete model;
    }
    {
        // Type mismatch must report a compile error cleanly without crashing
        Typeset::Model* model = Typeset::Model::fromSerial("print(1 + \"a\")");
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK((!mod->getErrors().empty() || mod->getModuleErrors() != nullptr));
        CHECK(verifyErrorSelectionsAndPaint(mod));
        project.clear();
        delete model;
    }
}

TEST_CASE("Inline arithmetic operators (-, unary -, *, implicit *, /, ÷, fraction) execute end-to-end", "[scripts][exec][arithmetic]") {
    auto runInline = [](const std::string& src) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    auto expectCompileError = [](const std::string& src) {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK((!mod->getErrors().empty() || mod->getModuleErrors() != nullptr));
        CHECK(verifyErrorSelectionsAndPaint(mod));
        project.clear();
        delete model;
    };

    {
        RunResult rr = runInline("print(10 - 3 - 2)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "5");
    }
    {
        RunResult rr = runInline("x = 5\nprint(-x, \", \", -(-x))");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "-5, 5");
    }
    {
        RunResult rr = runInline("x = 3\nprint(2 * 3 * 4, \", \", 2x)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "24, 6");
    }
    {
        // Forward slash, division sign ÷, and typeset fraction
        RunResult rr = runInline("print(7 / 2, \", \", 7 ÷ 2, \", \", ⁜frac⏴3⏵⏴4⏵)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "3.5, 3.5, 0.75");
    }
    {
        // Runtime arithmetic via mutable let bindings
        RunResult rr = runInline("let x ← 10\nlet y ← 4\nprint(x - y, \", \", -x, \", \", x * y, \", \", x / y)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "6, -10, 40, 2.5");
    }
    {
        // Runtime division by zero reports a runtime error cleanly
        RunResult rr = runInline("let z ← 0\nprint(1 / z)");
        REQUIRE(rr.finished);
        REQUIRE(rr.had_error);
        CHECK(rr.error_msg == "Division by zero");
    }
    {
        // Compile-time division by zero and type mismatches
        expectCompileError("print(1 / 0)");
        expectCompileError("print(⁜frac⏴1⏵⏴0⏵)");
        expectCompileError("print(\"a\" - \"b\")");
        expectCompileError("print(\"a\" * 2)");
        expectCompileError("print(1 / \"a\")");
    }
}

TEST_CASE("Inline Boolean algebra operators (¬, ∧, ∨) execute end-to-end", "[scripts][exec][boolean]") {
    auto runInline = [](const std::string& src) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    auto expectCompileError = [](const std::string& src) {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK((!mod->getErrors().empty() || mod->getModuleErrors() != nullptr));
        CHECK(verifyErrorSelectionsAndPaint(mod));
        project.clear();
        delete model;
    };

    {
        RunResult rr = runInline("print(¬false, \", \", true ∧ false, \", \", false ∨ true)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "true, false, true");
    }
    {
        // Symbolic Boolean ROBDD folding
        RunResult rr = runInline("sym a ∈ 𝔹\nprint(a ∧ ¬a, \", \", a ∨ ¬a, \", \", ¬(¬a) ∧ true)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "false, true, a");
    }
    {
        // Runtime mutable Boolean operations and identity/double-negation simplifications
        RunResult rr = runInline(
            "let a ← true\nlet b ← false\n"
            "print(¬a, \", \", ¬(¬a), \", \", a ∧ b, \", \", a ∨ b, \", \", true ∧ a, \", \", false ∨ b)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "false, true, false, true, true, false");
    }
    {
        // Compile-time identity drop & leading absorbing short-circuit on runtime operand
        Typeset::Model* model = Typeset::Model::fromSerial("let a ← true\ny = (true ∧ a ∧ true)\nz = (false ∧ a)");
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK(mod->getErrors().empty());
        const auto& pt = mod->getParseTree();
        REQUIRE(pt.getNumArgs(pt.root) == 3);
        ParseNode y_simp = pt.getSimplification(pt.rhs(pt.arg(pt.root, 1)));
        REQUIRE(y_simp != nullptr);
        CHECK(pt.getOp(y_simp) == Code::OP_IDENTIFIER);
        ParseNode z_simp = pt.getSimplification(pt.rhs(pt.arg(pt.root, 2)));
        REQUIRE(z_simp != nullptr);
        CHECK(pt.getOp(z_simp) == Code::OP_VALUE);
        project.clear();
        delete model;
    }
    {
        expectCompileError("print(¬1)");
        expectCompileError("print(1 ∧ true)");
        expectCompileError("print(\"a\" ∨ false)");
    }
}

TEST_CASE("Inline elementary math functions and typeset constructs execute end-to-end", "[scripts][exec][math]") {
    auto runInline = [](const std::string& src) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    auto expectCompileError = [](const std::string& src) {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        CHECK((!mod->getErrors().empty() || mod->getModuleErrors() != nullptr));
        CHECK(verifyErrorSelectionsAndPaint(mod));
        project.clear();
        delete model;
    };

    {
        // Typeset roots, binomial, abs, floor, ceil, factorial, mod, sgn
        RunResult rr = runInline(
            "print(⁜sqrt⏴16⏵, \", \", ⁜nrt⏴3⏵⏴27⏵, \", \", ⁜binom⏴5⏵⏴2⏵, \", \", "
            "|-7|, \", \", ⌊3.7⌋, \", \", ⌈3.2⌉, \", \", 5!, \", \", 17 % 5, \", \", sgn(-4))");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "4, 3, 10, 7, 3, 4, 120, 2, -1");
    }
    {
        // Trig, inverse trig, exp, ln, log, log_b, and hyperbolic functions
        RunResult rr = runInline(
            "print(sin(0), \", \", cos(0), \", \", tan(0), \", \", arcsin(0), \", \", arccos(1), \", \", arctan(0), \", \", "
            "exp(0), \", \", ln(1), \", \", log(100), \", \", log⁜_⏴2⏵(8), \", \", sinh(0), \", \", cosh(0), \", \", tanh(0))");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "0, 1, 0, 0, 0, 0, 1, 0, 2, 3, 0, 1, 0");
    }
    {
        // Runtime evaluation via mutable let
        RunResult rr = runInline("let x ← -9\nlet m ← 3\nprint(|x|, \", \", ⁜sqrt⏴|x|⏵, \", \", 5 % m)");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "9, 3, 2");
    }
    {
        // CONVERT_TOP_EXPRESSION (default): exact identities fold to exact numbers,
        // remaining concrete irrationals approximate to Float, out-of-domain reports error.
        RunResult rr = runInline("print(sin(π), \", \", cos(π/2), \", \", cos(π), \", \", ln(e))");
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == "0, 0, -1, 1");
    }
    {
        // sinh(π) and arcsinh(π) execute cleanly and produce valid typeset serial output
        RunResult rr1 = runInline("print(sinh(π))");
        REQUIRE(rr1.finished);
        REQUIRE_FALSE(rr1.had_error);
        CHECK(isValidSerial(rr1.output));

        RunResult rr2 = runInline("print(arcsinh(π))");
        REQUIRE(rr2.finished);
        REQUIRE_FALSE(rr2.had_error);
        CHECK(isValidSerial(rr2.output));

        // arcsin(π) is out of real domain [-1, 1] -> compile-time math domain error
        expectCompileError("print(arcsin(π))");
    }
    {
        // Symbolic ValueSystem output for arcsin(π), arcsinh(π), sinh(π) must be valid typeset serial
        ValueSystem vs;
        ValueIndex pi = vs.createIrrationalNumber<Code::OP_PI>();
        for(Code::Op op : {Code::OP_ARCSINE, Code::OP_HYPERBOLIC_ARCSINE, Code::OP_HYPERBOLIC_SINE}){
            std::string out;
            vs.writeValue(vs.unaryScalarMath(op, pi), out);
            CAPTURE(out);
            CHECK(isValidSerial(out));
        }
    }
    {
        expectCompileError("print(⁜sqrt⏴\"a\"⏵)");
        expectCompileError("print(1 % 0)");
    }
}

TEST_CASE("Concrete comparisons and assert end-to-end", "[scripts][comparisons]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        compile_err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Constant-folded and runtime scalar, boolean, string, and chained comparisons
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let x ← 2\n"
            "let y ← 5\n"
            "assert(x < y)\n"
            "assert(x ≤ 2)\n"
            "assert(y > x)\n"
            "assert(y ≥ 5)\n"
            "assert(1 < x < y ≤ 5)\n"
            "assert(10 > y > x ≥ 2)\n"
            "assert(x = 2)\n"
            "assert(x ≠ y)\n"
            "assert(\"abc\" = \"abc\")\n"
            "assert(\"abc\" ≠ \"def\")\n"
            "assert((x < y) = true)\n"
            "assert(π < 4)\n"
            "assert(123456789012345678901234567890 < 123456789012345678901234567891)\n"
            "print(x < y, \", \", x = y, \", \", x ≠ y, \", \", 1 < x < y)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "true, false, true, true");
    }

    // Statically false assert is a compile-time error
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("assert(1 > 2)", compile_err, err_msg);
        CHECK(compile_err);
    }

    // Dynamically false assert produces runtime error
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun("let a ← 1\nassert(a > 2)", compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK(rr.had_error);
        CHECK(rr.error_msg == "Assertion failed");
    }

    // Type errors: non-Boolean assert, mismatched equality types, ordering on strings
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("assert(42)", compile_err, err_msg);
        CHECK(compile_err);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("print(1 = \"1\")", compile_err, err_msg);
        CHECK(compile_err);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("print(\"a\" < \"b\")", compile_err, err_msg);
        CHECK(compile_err);
    }
}

TEST_CASE("Exponentiation and Complex Support policy end-to-end", "[scripts][power]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        compile_err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Constant-folded and runtime exponentiation (^ and ⁜^)
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let a ← 2\n"
            "let b ← 3\n"
            "print(2^3, \", \", 2⁜^⏴-3⏵, \", \", (-2)^3, \", \", a^b, \", \", 9^0.5)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "8, 0.125, -8, 8, 3");
    }

    // ZeroToZeroPower policy: Undefined (default), Zero, One
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("print(0^0)", compile_err, err_msg);
        CHECK(compile_err);
        CHECK(err_msg.find("Zero To Zero Power") != std::string::npos);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "⁜settings⏴ZeroToZeroPower=Zero⏵\nprint(0^0)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "0");
    }
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "⁜settings⏴ZeroToZeroPower=One⏵\nprint(0^0)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "1");
    }

    // Complex Support disabled (default) gives helpful domain error on complex-producing ops
    for(const std::string& expr : {
            std::string("print((-2)^0.5)"),
            std::string("print(⁜sqrt⏴-1⏵)"),
            std::string("print(ln(-1))"),
            std::string("print(arcsin(π))")}) {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun(expr, compile_err, err_msg);
        CAPTURE(expr);
        CHECK(compile_err);
        CHECK(err_msg.find("Complex Support") != std::string::npos);
    }

    // Runtime complex domain error in real-only mode
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun("let x ← -4\nprint(⁜sqrt⏴x⏵)", compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK(rr.had_error);
        CHECK(rr.error_msg.find("Complex Support") != std::string::npos);
    }

    // Complex Support enabled widens inferred type to Complex (without real-only error)
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("⁜settings⏴ComplexSupport=Enabled⏵\nprint(⁜sqrt⏴-1⏵)", compile_err, err_msg);
        CHECK(compile_err);
        CHECK(err_msg == "Complex arithmetic is not yet implemented");
    }

    // Scalar cross product (×), erf/erfc, and matrix cross product error
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun("print(3×4, \", \", erf(0), \", \", erfc(0))", compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "12, 0, 1");
    }
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun("print(⁜[3x1]⏴1⏵⏴0⏵⏴0⏵ × ⁜[3x1]⏴0⏵⏴1⏵⏴0⏵)", compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "⁜[3x1]⏴0⏵⏴0⏵⏴1⏵");
    }
}

TEST_CASE("Control flow (if/else, while, for, break/continue, switch, reassign) end-to-end", "[scripts][control_flow]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        compile_err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // if / else + reassignment
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let x ← 3\n"
            "if(x > 2){\n"
            "    y = 10\n"
            "    x ← x + y\n"
            "}else{\n"
            "    x ← 0\n"
            "}\n"
            "if(x < 10) x ← -1\n"
            "else x ← x + 1\n"
            "print(x)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "14");
    }

    // while with continue and break
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let sum ← 0\n"
            "let i ← 0\n"
            "while(i < 10){\n"
            "    i ← i + 1\n"
            "    if(i % 2 = 0) continue\n"
            "    if(i > 7) break\n"
            "    sum ← sum + i\n"
            "}\n"
            "print(sum)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "16");
    }

    // for loop with local loop variable and continue/break
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let prod ← 1\n"
            "for(let i ← 1; i ≤ 6; i ← i + 1){\n"
            "    if(i = 3) continue\n"
            "    if(i = 6) break\n"
            "    prod ← prod * i\n"
            "}\n"
            "print(prod)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "40");
    }

    // switch with scalars, strings, empty-case fallthrough, default, and empty switch
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let k ← 0\n"
            "switch(k){\n"
            "    case 0:\n"
            "    case 3: print(\"Hello\")\n"
            "    case 1: print(\"No\")\n"
            "    default: print(\"!\")\n"
            "}\n"
            "switch(\"⁜frac⏴2⏵⏴3⏵\"){\n"
            "    case \"Start\": print(\"X\")\n"
            "    case \"⁜frac⏴2⏵⏴3⏵\": print(\" world\")\n"
            "    default: print(\"Y\")\n"
            "}\n"
            "switch(99){\n"
            "    case 1: print(\"X\")\n"
            "    default:\n"
            "    case 5: print(\"!\")\n"
            "}\n"
            "switch(42){}",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "Hello world!");
    }

    // Duplicate case / duplicate default / non-Boolean while condition are compile errors
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("switch(1){ case 1: print(1)\n case 1: print(2) }", compile_err, err_msg);
        CHECK(compile_err);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("switch(1){ default: print(1)\n default: print(2) }", compile_err, err_msg);
        CHECK(compile_err);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("while(1){ break }", compile_err, err_msg);
        CHECK(compile_err);
    }
}

TEST_CASE("Big operators (summation and product) end-to-end", "[scripts][big_ops]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        compile_err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Inclusive sum, inclusive product, empty range identities, dynamic bounds, and nested sums
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "let n ← 5\n"
            "print(⁜sum2⏴n⏵⏴i=1⏵i, \", \", "
            "⁜prod2⏴n⏵⏴i=1⏵i, \", \", "
            "⁜sum2⏴0⏵⏴i=1⏵i, \", \", "
            "⁜prod2⏴0⏵⏴i=1⏵i, \", \", "
            "⁜sum2⏴3⏵⏴i=1⏵⁜sum2⏴i⏵⏴j=1⏵(i*j))",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "15, 120, 0, 1, 25");
    }

    // Non-integer bound and non-scalar body are compile errors
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("print(⁜sum2⏴3.5⏵⏴i=1⏵i)", compile_err, err_msg);
        CHECK(compile_err);
    }
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun("print(⁜sum2⏴3⏵⏴i=1⏵\"a\")", compile_err, err_msg);
        CHECK(compile_err);
    }
}

TEST_CASE("Direct functions (recursion, defaults, keyword args, return) end-to-end", "[scripts][functions]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        compile_err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Recursion (deduced return type from base case), default parameters, keyword arguments, early empty return
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "alg fact(n){\n"
            "    if(n ≤ 1) return 1\n"
            "    return n * fact(n - 1)\n"
            "}\n"
            "alg linear(x, m = 2, b = 1){\n"
            "    return m * x + b\n"
            "}\n"
            "alg maybePrint(flag){\n"
            "    if(¬flag) return\n"
            "    print(\"ok\")\n"
            "}\n"
            "print(fact(6), \", \", linear(3), \", \", linear(3, b = 10), \", \", linear(3, b = 4, m = 5), \", \")\n"
            "maybePrint(false)\n"
            "maybePrint(true)",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "720, 7, 16, 19, ok");
    }

    // Recursion before any non-recursive return still requires a return type specifier
    {
        bool compile_err = false;
        std::string err_msg;
        compileAndRun(
            "alg bad(n){\n"
            "    return bad(n - 1)\n"
            "}\n"
            "print(bad(3))",
            compile_err, err_msg);
        CHECK(compile_err);
        CHECK(err_msg.find("Recursive function requires return type specifier") != std::string::npos);
    }
}

TEST_CASE("Closures (shared ref capture and value capture isolation) end-to-end", "[scripts][closures]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = false;
        compile_err_msg.clear();
        if(mod){
            for(const Error& e : mod->getErrors()){
                had_compile_errors = true;
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                had_compile_errors = true;
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Shared mutable ref-capture cell between sibling closures
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "alg makeCounter(){\n"
            "    let x ← 0\n"
            "    alg incr(){\n"
            "        x ← x + 1\n"
            "        return x\n"
            "    }\n"
            "    alg decr(){\n"
            "        x ← x - 1\n"
            "        return x\n"
            "    }\n"
            "    print(incr(), \", \", incr(), \", \", decr(), \", \")\n"
            "    return incr\n"
            "}\n"
            "c = makeCounter()\n"
            "print(c(), \", \", c())",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "1, 2, 1, 2, 3");
    }

    // Value capture ([x]) snapshots x at closure creation; ref capture observes later mutation
    {
        bool compile_err = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "alg outer(){\n"
            "    let x ← 10\n"
            "    alg byVal[x]() return x\n"
            "    alg byRef() return x\n"
            "    x ← 99\n"
            "    print(byVal(), \", \", byRef())\n"
            "}\n"
            "outer()",
            compile_err, err_msg);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(compile_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "10, 99");
    }
}

TEST_CASE("Implicit multiplication and ambiguous parenthetical precedence end-to-end", "[scripts][implicit_mult]") {
    auto compileAndRun = [](const std::string& src, bool& had_compile_errors, std::string& compile_err_msg) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_compile_errors = false;
        compile_err_msg.clear();
        if(mod){
            for(const Error& e : mod->getErrors()){
                had_compile_errors = true;
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                had_compile_errors = true;
                if(!compile_err_msg.empty()) compile_err_msg += "; ";
                compile_err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_compile_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    bool compile_err = false;
    std::string err_msg;
    RunResult rr = compileAndRun(
        "x = 2\n"
        "x⁜^⏴*⏵ = 3\n"
        "x⁜_⏴a⏵ = 3\n"
        "assert(4/2x = 4/(2x))\n"
        "assert(2x! = 2(x!))\n"
        "alg h(a) return 3/a\n"
        "assert(h(x)⁜^⏴2⏵ = (h(x))⁜^⏴2⏵)\n"
        "assert(x(x)⁜^⏴2⏵ = x * x⁜^⏴2⏵)\n"
        "assert(h(x)! = (h(x))!)\n"
        "assert(x(x)! = x(x!))\n"
        "assert(h(x)x = (h(x))*x)\n"
        "assert(h(x) h(x) = h(x) * h(x))\n"
        "assert(sin(x)⁜^⏴2⏵ = (sin(x))⁜^⏴2⏵)\n"
        "assert(log(x)⁜^⏴2⏵ = (log(x))⁜^⏴2⏵)\n"
        "assert(log⁜_⏴2⏵(x)⁜^⏴2⏵ = (log⁜_⏴2⏵(x))⁜^⏴2⏵)\n"
        "assert(sin(x)x = sin(x)*x)\n"
        "assert(xx⁜^⏴2⏵ = x x⁜^⏴2⏵)\n"
        "assert(xx! = x (x!))\n"
        "assert(xh(x) = x*h(x))\n"
        "assert(xh(x)⁜^⏴2⏵ = x((h(x))^2))\n"
        "assert(xx⁜^⏴*⏵(x)⁜^⏴2⏵ = x * x⁜^⏴*⏵ * x^2)\n"
        "assert(xx⁜^⏴*⏵ = x x⁜^⏴*⏵)\n"
        "assert(xx⁜_⏴a⏵ = x x⁜_⏴a⏵)\n"
        "r⁜_⏴i⏵ = 5/π\n"
        "r⁜_⏴o⏵ = 10/π\n"
        "V = π(r⁜_⏴o⏵^2 - r⁜_⏴i⏵^2)π\n"
        "print(V)",
        compile_err, err_msg);
    INFO("Compile errors: " << err_msg);
    CHECK_FALSE(compile_err);
    CHECK(rr.finished);
    CHECK_FALSE(rr.had_error);
    CHECK(rr.output == "75");
}

TEST_CASE("Attached comments resolve right-of-declaration then above", "[scripts][comments]") {
    const std::string src =
        "//Multiply two numbers\n"
        "alg mul(\n"
        "    x, //The left-hand side\n"
        "    y  //The right-hand side\n"
        "){\n"
        "    //Line 1 above\n"
        "    //Line 2 above\n"
        "    let ans ← x * y\n"
        "    return ans\n"
        "}\n"
        "//Above a\n"
        "a = 1 //Right of a\n"
        "b = 2\n";

    Typeset::Model* model = Typeset::Model::fromSerial(src);
    model->updateLayout();
    Project project;
    project.openProject(*model);
    waitForCompilation(project);
    Module* mod = project.getModule(model);
    REQUIRE(mod != nullptr);

    const auto& pt = mod->getParseTree();
    auto findComment = [&](std::string_view name) -> std::string {
        std::string found = "<missing>";
        auto visit = [&](auto& self, ParseNode pn) -> void {
            if(pn == nullptr || found != "<missing>") return;
            if(const Symbol* sym = pt.getSym(pn)){
                if(sym->parse_node == pn && pt.getSelection(pn).str() == name){
                    const Typeset::Selection* c = sym->getComment();
                    found = c ? c->str() : std::string();
                    return;
                }
            }
            for(size_t i = 0; i < pt.getNumArgs(pn); i++) self(self, pt.arg(pn, i));
        };
        visit(visit, pt.root);
        return found;
    };

    CHECK(findComment("mul") == "//Multiply two numbers");
    CHECK(findComment("x") == "//The left-hand side");
    CHECK(findComment("y") == "//The right-hand side");
    CHECK(findComment("ans") == "//Line 1 above\n    //Line 2 above");
    CHECK(findComment("a") == "//Right of a");
    CHECK(findComment("b").empty());

    project.clear();
    delete model;
}

TEST_CASE("Import by absolute path end-to-end", "[scripts][imports]") {
    const auto target_path = std::filesystem::canonical(
        utf8Path(BASE_TEST_DIR "/interpreter_scripts/in/hello_world.π"));
    std::string target_str = toUtf8String(target_path);
    std::replace(target_str.begin(), target_str.end(), '\\', '/');

    const std::string src =
        "import " + target_str + "\n"
        "hello_world.helloWorld()";

    Typeset::Model* model = Typeset::Model::fromSerial(src);
    model->updateLayout();
    Project project;
    project.openProject(*model);
    waitForCompilation(project);

    Module* mod = project.getModule(model);
    REQUIRE(mod != nullptr);
    std::string compile_errs;
    for(const Error& e : mod->getErrors()){
        if(!compile_errs.empty()) compile_errs += "; ";
        compile_errs += e.getMessage();
    }
    for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
        if(!compile_errs.empty()) compile_errs += "; ";
        compile_errs += me->getError().getMessage();
    }
    INFO("Compile errors: " << compile_errs);
    CHECK(compile_errs.empty());

    RunResult rr = runProjectAndCapture(project);
    project.clear();
    delete model;

    INFO("Runtime error: " << rr.error_msg);
    CHECK(rr.finished);
    CHECK_FALSE(rr.had_error);
    CHECK(rr.output == "Hello world!Hello world!");
}

TEST_CASE("Matrices Stage 1 end-to-end and ScalarFrom1x1Matrix setting", "[scripts][matrices]") {
    auto compileAndRun = [](const std::string& src, bool& had_errors, std::string& err_msg, bool& had_warnings) -> RunResult {
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        had_errors = (mod == nullptr) || !mod->getErrors().empty() || mod->getModuleErrors() != nullptr;
        had_warnings = (mod != nullptr) && (!mod->getWarnings().empty() || mod->getModuleWarnings() != nullptr);
        err_msg.clear();
        if(mod != nullptr){
            for(const Error& e : mod->getErrors()){
                if(!err_msg.empty()) err_msg += "; ";
                err_msg += e.getMessage();
            }
            for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
                if(!err_msg.empty()) err_msg += "; ";
                err_msg += me->getError().getMessage();
            }
        }
        RunResult rr;
        if(!had_errors) rr = runProjectAndCapture(project);
        project.clear();
        delete model;
        return rr;
    };

    // Matrix arithmetic, powers, pseudoinverse, approx, block matrices, zeros/ones/identity
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "A = ⁜[2x2]⏴1⏵⏴2⏵⏴3⏵⏴4⏵\n"
            "B = ⁜[2x2]⏴5⏵⏴6⏵⏴7⏵⏴8⏵\n"
            "assert(A + B = ⁜[2x2]⏴6⏵⏴8⏵⏴10⏵⏴12⏵)\n"
            "assert(B - A = ⁜[2x2]⏴4⏵⏴4⏵⏴4⏵⏴4⏵)\n"
            "assert(-A = ⁜[2x2]⏴-1⏵⏴-2⏵⏴-3⏵⏴-4⏵)\n"
            "assert(2 * A = ⁜[2x2]⏴2⏵⏴4⏵⏴6⏵⏴8⏵)\n"
            "assert(A / 2 = ⁜[2x2]⏴0.5⏵⏴1⏵⏴1.5⏵⏴2⏵)\n"
            "assert(A⁜^⏴0⏵ = I⁜_⏴2×2⏵)\n"
            "assert(A⁜^⏴2⏵ = ⁜[2x2]⏴7⏵⏴10⏵⏴15⏵⏴22⏵)\n"
            "assert(A⁜^⏴-1⏵ * A ≈ I⁜_⏴2×2⏵)\n"
            "assert(A⁜^⏴+⏵ * A ≈ I⁜_⏴2×2⏵)\n"
            "assert(0⁜_⏴2×2⏵ + 1⁜_⏴2×2⏵ = ⁜[2x2]⏴1⏵⏴1⏵⏴1⏵⏴1⏵)\n"
            "v = ⁜[1x3]⏴1⏵⏴2⏵⏴3⏵\n"
            "assert(len(v) = 3)\n"
            "C = ⁜[2x2]⏴I⁜_⏴2×2⏵⏵⏴I⏵⏴0⏵⏴I⁜_⏴2×2⏵⏵\n"
            "assert(rows(C) = 4 ∧ cols(C) = 4)\n"
            "print(\"ok\")",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "ok");
    }

    // ScalarFrom1x1Matrix = Ignore (default): silent cast
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "m = I⁜_⏴1×1⏵ * 5\n"
            "print(m + 2)",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK_FALSE(had_warn);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "7");
    }

    // ScalarFrom1X1Matrix = Warn: emits warning, still executes
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "⁜settings⏴ScalarFrom1X1Matrix=Warn⏵\n"
            "m = I⁜_⏴1×1⏵ * 5\n"
            "print(m + 2)",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK(had_warn);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "7");
    }

    // Matrix multiplication dimension error message includes dimensions and spans both args
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        compileAndRun(
            "A = I⁜_⏴3×2⏵\n"
            "B = I⁜_⏴3×3⏵\n"
            "C = A * B",
            had_err, err_msg, had_warn);
        CHECK(had_err);
        CHECK(err_msg.find("Cannot multiply 3×2 matrix by 3×3 matrix") != std::string::npos);
    }

    // ScalarFrom1X1Matrix = Error: compile error with settings tip
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        compileAndRun(
            "⁜settings⏴ScalarFrom1X1Matrix=Error⏵\n"
            "m = I⁜_⏴1×1⏵ * 5\n"
            "print(m + 2)",
            had_err, err_msg, had_warn);
        CHECK(had_err);
        CHECK(err_msg.find("Implicit conversion from 1×1 matrix to scalar") != std::string::npos);
        CHECK(err_msg.find("\n(Choose setting") != std::string::npos);
    }

    // Symbolic differentiation (declared sym and unbound variable)
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "sym x\n"
            "print(⁜frac⏴∂⏵⏴∂x⏵ (x⁜^⏴3⏵ + sin(x)), \"\\n\")\n"
            "print(⁜frac⏴∂⏵⏴∂y⏵ (y⁜^⏴2⏵ + 3y))",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "3x⁜^⏴2⏵ + cos(x)\n2y + 3");
    }

    // Forward-mode AD: const scalar, trig/exp/sqrt, and vector Jacobian
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "x = 0\n"
            "print(⁜frac⏴∂⏵⏴∂x⏵ sin(x), \", \", ⁜frac⏴∂⏵⏴∂x⏵ exp(x), \"\\n\")\n"
            "y = 4\n"
            "print(⁜frac⏴∂⏵⏴∂y⏵ ⁜sqrt⏴y⏵, \"\\n\")\n"
            "v = ⁜[2x1]⏴2⏵⏴3⏵\n"
            "f(u) = ⁜[2x1]⏴u⁜_⏴0⏵⁜^⏴2⏵ + u⁜_⏴1⏵⏵⏴u⁜_⏴0⏵ * u⁜_⏴1⏵⏵\n"
            "print(⁜frac⏴∂f(v)⏵⏴∂v⏵)",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "1, 1\n0.25\n⁜[2x2]⏴4⏵⏴1⏵⏴3⏵⏴2⏵");
    }

    // Adaptive Gauss-Kronrod definite integrals + Leibniz rule with forward-mode AD
    {
        bool had_err = false, had_warn = false;
        std::string err_msg;
        RunResult rr = compileAndRun(
            "assert(⁜int2⏴π⏵⏴0⏵ sin(x) ⅆx ≈ 2)\n"
            "assert(⁜int2⏴1⏵⏴0⏵ ⁜frac⏴4⏵⏴1 + x⁜^⏴2⏵⏵ ⅆx ≈ π)\n"
            "assert(⁜int2⏴0⏵⏴1⏵ x ⅆx ≈ -0.5)\n"
            "assert(⁜int2⏴2⏵⏴2⏵ x⁜^⏴2⏵ ⅆx = 0)\n"
            "a = 3\n"
            "assert(⁜frac⏴∂⏵⏴∂a⏵ (⁜int2⏴a⏵⏴0⏵ x⁜^⏴2⏵ ⅆx) ≈ 9)\n"
            "k = 2\n"
            "assert(⁜frac⏴∂⏵⏴∂k⏵ (⁜int2⏴1⏵⏴0⏵ k * x⁜^⏴2⏵ ⅆx) ≈ ⁜frac⏴1⏵⏴3⏵)\n"
            "assert(⁜binom⏴0⏵⏴0⏵ = 1)\n"
            "assert(|⁜[2x2]⏴1⏵⏴2⏵⏴3⏵⏴4⏵| = -2)\n"
            "assert(|⁜[3x3]⏴2⏵⏴0⏵⏴0⏵⏴0⏵⏴3⏵⏴0⏵⏴0⏵⏴0⏵⏴5⏵| = 30)\n"
            "assert(exp(0⁜_⏴2×2⏵) ≈ I⁜_⏴2×2⏵)\n"
            "assert(2⁜^⏴I⁜_⏴2×2⏵⏵ ≈ 2 * I⁜_⏴2×2⏵)\n"
            "t = 0\n"
            "W = ⁜[2x2]⏴0⏵⏴-1⏵⏴1⏵⏴0⏵\n"
            "assert(⁜frac⏴∂⏵⏴∂t⏵ exp(t * W) ≈ W)\n"
            "b = 3\n"
            "assert(⁜frac⏴∂⏵⏴∂b⏵ (b⁜^⏴I⁜_⏴2×2⏵⏵) ≈ I⁜_⏴2×2⏵)\n"
            "print(\"ok\")",
            had_err, err_msg, had_warn);
        INFO("Compile errors: " << err_msg);
        CHECK_FALSE(had_err);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == "ok");
    }
}

TEST_CASE("Stopping and restarting running programs does not crash", "[scripts][exec][stop]") {
    SECTION("Infinite while loop stops asynchronously and old messages are ignored") {
        Typeset::Model* model = Typeset::Model::fromSerial("let i ← 0\nwhile(true){\n    i ← i + 1\n}");
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        REQUIRE(mod->getErrors().empty());
        REQUIRE(mod->getModuleErrors() == nullptr);

        REQUIRE(project.run());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Message msg;
        REQUIRE_FALSE(project.getThreadMessage(msg));

        const auto t0 = std::chrono::steady_clock::now();
        project.stop();
        const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - t0).count();

        CHECK(elapsed_ms < 500);

        // Old program thread messages must be completely ignored by Project after stop()
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        CHECK_FALSE(project.getThreadMessage(msg));

        // Clearing while a loop is running must also stop asynchronously without crashing
        REQUIRE(project.run());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        project.clear();
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        delete model;
    }

    SECTION("Stopping, overlapping-restarting, and re-running csg_ik.π succeeds cleanly") {
        const auto in_path = utf8Path(BASE_TEST_DIR "/interpreter_scripts/in/csg_ik.π");
        const auto out_path = utf8Path(BASE_TEST_DIR "/interpreter_scripts/out/csg_ik.π");

        std::string src;
        REQUIRE(readScriptFile(in_path, src));
        std::string expected;
        REQUIRE(readScriptFile(out_path, expected));

        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(in_path);
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);

        // Start csg_ik.π and stop it asynchronously mid-execution
        REQUIRE(project.run());
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        project.stop();

        // Messages from the stopped run must be ignored
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
        Message msg;
        CHECK_FALSE(project.getThreadMessage(msg));

        // Rapid overlapping run() calls create fresh ProgramData instances on shared
        // read-only modules without racing or crashing
        for(int i = 0; i < 4; ++i){
            REQUIRE(project.run());
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        project.stop();

        // Re-running to completion after stopping must still produce exact expected output
        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;

        INFO("Runtime error: " << rr.error_msg);
        REQUIRE(rr.finished);
        REQUIRE_FALSE(rr.had_error);
        CHECK(rr.output == expected);
    }
}

TEST_CASE("WIP interpreter scripts execution (run manually with [.wip])", "[.wip][scripts][exec]") {
    const auto scripts = listScripts(BASE_TEST_DIR "/interpreter_scripts/in");
    const auto out_dir = utf8Path(BASE_TEST_DIR "/interpreter_scripts/out");
    REQUIRE_FALSE(scripts.empty());

    for(const auto& path : scripts){
        const std::string name = toUtf8String(path.filename());
        if(kEnabledExecScripts.count(name) || kWipInScripts.count(name)) continue;

        CAPTURE(name);
        std::string src;
        REQUIRE(readScriptFile(path, src));
        std::string expected;
        REQUIRE(readScriptFile(out_dir / path.filename(), expected));

        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->path = std::filesystem::canonical(path);
        model->updateLayout();

        Project project;
        project.openProject(*model);
        waitForCompilation(project);

        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        std::string compile_errs;
        for(const Error& e : mod->getErrors()){
            if(!compile_errs.empty()) compile_errs += "; ";
            compile_errs += e.getMessage();
        }
        for(const ModuleError* me = mod->getModuleErrors(); me != nullptr; me = me->getNext()){
            if(!compile_errs.empty()) compile_errs += "; ";
            compile_errs += me->getError().getMessage();
        }
        INFO("Compile errors: " << compile_errs);
        CHECK(compile_errs.empty());

        RunResult rr = runProjectAndCapture(project);
        project.clear();
        delete model;

        INFO("Runtime error: " << rr.error_msg);
        CHECK(rr.finished);
        CHECK_FALSE(rr.had_error);
        CHECK(rr.output == expected);
    }
}
