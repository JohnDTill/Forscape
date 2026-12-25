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
