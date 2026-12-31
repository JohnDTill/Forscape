#include <catch2/catch_session.hpp>
#include <catch2/catch_test_macros.hpp>

#include "forscape_code_model.h"
#include "forscape_message.h"
#include "forscape_module.h"
#include "forscape_project.h"
#include "typeset_label.h"
#include "typeset_model.h"
#include "typeset_painter.h"
#include "typeset_recommender.h"
#include "typeset_themes.h"
#include "typeset_tooltip.h"

#include <QApplication>
#include <QImage>
#include <QSet>
#include <chrono>
#include <thread>

#ifdef _MSC_VER
#include <crtdbg.h>
#endif

using namespace Forscape;

static void waitForCompilation(Project& project) {
    Message msg;
    for(int i = 0; i < 500; ++i){
        while(project.getThreadMessage(msg)){
            if(msg.type == MT_CompilationCompleted) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

int main(int argc, char* argv[]) {
    #ifdef _MSC_VER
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

    return Catch::Session().run(argc, argv);
}

TEST_CASE("Project parses and links incremental edits for x = 2 without crashing") {
    for(const char* src : {"x", "x =", "x = 2"}){
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);
        if(std::string_view(src) == "x = 2"){
            REQUIRE(mod->getErrors().empty());
            REQUIRE(mod->getModuleErrors() == nullptr);
            std::vector<std::string> globals;
            mod->getGlobalVariables(globals);
            REQUIRE(globals.size() == 1);
            REQUIRE(globals[0] == "x");
        }
        project.clear();
        delete model;
    }
}

TEST_CASE("Typeset::Label paints visible content over its QFrame") {
    Typeset::Label label;
    label.clear();
    label.appendSerial("x: ℤ\n = 2");
    label.setFontSize(8.5);
    label.updateModel();
    label.fitToContents();

    QImage img = label.grab().toImage();
    REQUIRE(img.width() > 20);
    REQUIRE(img.height() > 20);

    // Count distinct pixel colours in the interior to confirm text was not
    // painted over by QFrame::paintEvent.
    QSet<QRgb> interior_colours;
    for(int y = 4; y < img.height() - 4; ++y){
        for(int x = 4; x < img.width() - 4; ++x){
            interior_colours.insert(img.pixel(x, y));
        }
    }
    REQUIRE(interior_colours.size() > 2);
}

TEST_CASE("Malformed inputs and nested constructs produce valid Selections and paint errors without crashing") {
    const std::vector<std::string> cases = {
        // Incomplete expressions & statements
        "",
        "=",
        "x =",
        "x = 1 +",
        "x = (1 + 2",
        "x = (1 + ",
        "x = )",
        "x = [1, 2",
        "x = \"unterminated",
        "x = 1 + * 2",
        "if",
        "if x",
        "if (x",
        "if x {",
        "for",
        "for i",
        "for (i = 0;",
        "while",
        "while (",
        "switch",
        "switch x {",
        "switch x { case }",
        "alg f(",
        "alg f(x",
        "alg f(x) =",
        "alg f(x) {",
        "return",
        "break",
        "continue",
        "import",
        "from",
        "from a import",
        "enum",
        "enum E {",
        "sym",
        "sym x:",
        // Nested constructs with malformed/empty/incomplete contents
        "⁜frac⏴⏵⏴⏵",
        "⁜frac⏴1 +⏵⏴2⏵",
        "⁜frac⏴1⏵⏴2 +⏵",
        "x = ⁜frac⏴1 +⏵⏴2⏵ + 3",
        "x = ⁜frac⏴(1 + 2⏵⏴3⏵",
        "x = 2⁜^⏴⏵",
        "x = 2⁜^⏴1 +⏵",
        "x = 2⁜^⏴1 +⏵ + 3",
        "x = a⁜_⏴⏵",
        "x = a⁜_⏴1 +⏵",
        "x = ⁜sqrt⏴⏵",
        "x = ⁜sqrt⏴1 +⏵",
        "x = ⁜[2x2]⏴1⏵⏴2 +⏵⏴3⏵⏴⏵",
        "x = ⁜[1x1]⏴1⏵",
        "x = ⁜{2⏴1 +⏵⏴x > 0⏵⏴2⏵⏴⏵",
        "x = ⁜sum2⏴i = 1⏵⏴n⏵",
        "x = ⁜sum2⏴i =⏵⏴n⏵ i",
        "x = ⁜sum2⏴i = 1⏵⏴n +⏵ i",
        "x = ⁜int2⏴0⏵⏴1⏵",
        "x = ⁜int2⏴0 +⏵⏴1⏵ x",
        "x = ⁜binom⏴n +⏵⏴k⏵",
        "x = ⁜nrt⏴⏵⏴x⏵",
        "x = ⁜lim⏴x⏵⏴x⏵",
        "print(⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "print(⁜[2x2]⏴1⏵⏴2⏵⏴3⏵⏴4⏵",
        "print(⁜[2x2]⏴1 +⏵⏴2⏵⏴3⏵⏴4⏵)",
        "print(⁜frac⏴⏵⏴⏵",
        "print(⁜frac⏴1 +⏵⏴2⏵)",
        "assert(⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "plot(⁜frac⏴⏵⏴⏵",
        "sin(⁜frac⏴⏵⏴⏵",
        "f(⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "[⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "(⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "{⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "{⁜[2x2]⏴1 +⏵⏴2⏵⏴3⏵⏴4⏵",
        "{1, ⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "‖⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        "⟨⁜[2x2]⏴⏵⏴⏵⏴⏵⏴⏵",
        // Multi-line errors with constructs
        "x = ⁜frac⏴1 +⏵⏴2⏵\ny = 3",
        "x = (1 +\n⁜frac⏴2 +⏵⏴3⏵",
        "alg f(x) {\n  y = ⁜frac⏴x +⏵⏴2⏵\n",
        // Deeply nested constructs with errors
        "x = ⁜frac⏴⁜frac⏴1 +⏵⏴2⏵⏵⏴⁜sqrt⏴3 +⏵⏵",
        // Shadowing / bad read / type errors
        "x = y + 1",
        "x = 1\nx = 2",
        "x = 1\ny = x.foo",
        "x = 1(2)",
    };

    for(const std::string& src : cases){
        CAPTURE(src);
        Typeset::Model* model = Typeset::Model::fromSerial(src);
        model->updateLayout();
        Project project;
        project.openProject(*model);
        waitForCompilation(project);
        Module* mod = project.getModule(model);
        REQUIRE(mod != nullptr);

        // Exercise every error's Selection: validity, geometry, hit-test, string, and painting
        QImage img(200, 100, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::white);
        QPainter qp(&img);
        Typeset::Painter painter(qp, 0, 0, 200, 100);

        for(const Error& err : mod->getErrors()){
            #ifndef NDEBUG
            REQUIRE(err.sel.inValidState());
            #endif
            (void)err.sel.yTop();
            (void)err.sel.yBot();
            (void)err.sel.containsWithEmptyMargin(0, 0);
            (void)err.sel.str();
            err.sel.paintError(painter);
        }

        project.clear();
        delete model;
    }
}
