#include <catch2/catch_test_macros.hpp>

#include "construct_codes.h"
#include "forscape_serial.h"
#include "forscape_unicode.h"
#include "typeset_construct.h"
#include "typeset_controller.h"
#include "typeset_keywords.h"
#include "typeset_line.h"
#include "typeset_model.h"
#include "typeset_text.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

using namespace Forscape;

static std::filesystem::path utf8Path(std::string_view p) {
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(p.data()),
        reinterpret_cast<const char8_t*>(p.data() + p.size()));
}

static std::string readTextFile(std::string_view path) {
    std::ifstream in(utf8Path(path));
    REQUIRE(in.is_open());
    std::stringstream buffer;
    buffer << in.rdbuf();
    std::string str = buffer.str();
    str.erase(std::remove(str.begin(), str.end(), '\r'), str.end());
    return str;
}

static size_t bytesInCodepoint(char ch) noexcept {
    if((static_cast<unsigned char>(ch) >> 7) == 0) return 1;
    if((static_cast<unsigned char>(ch) & (1 << 5)) == 0) return 2;
    if((static_cast<unsigned char>(ch) & (1 << 4)) == 0) return 3;
    return 4;
}

TEST_CASE("All Typeset::Keywords entries are valid serial strings", "[typeset][keywords]") {
    REQUIRE_FALSE(Typeset::Keywords::map.empty());
    for(const auto& entry : Typeset::Keywords::map){
        CAPTURE(entry.first, entry.second);
        CHECK(isValidSerial(entry.second));
    }
}

TEST_CASE("Typeset Model load/save roundtrips serial_valid.π cleanly", "[typeset][serial]") {
    const std::string input = readTextFile(BASE_TEST_DIR "/interpreter_scripts/serial_valid.π");
    Typeset::Model* model = Typeset::Model::fromSerial(input);
    REQUIRE(model != nullptr);
    CHECK(model->toSerial() == input);
    delete model;
}

TEST_CASE("Typeset Controller traverses and selects serial_valid.π accurately", "[typeset][controller]") {
    const std::string input = readTextFile(BASE_TEST_DIR "/interpreter_scripts/serial_valid.π");
    Typeset::Model* model = Typeset::Model::fromSerial(input);
    Typeset::Controller controller(model);

    controller.selectAll();
    while(!controller.atEnd()) controller.selectNextChar();
    CHECK(controller.selectedText() == input);

    controller.moveToStartOfDocument();
    size_t curr = 0;

    while(!controller.atEnd()){
        const char ch = input[curr];

        if(isUnicodeChar<CONSTRUCT_STRVIEW>(&input[curr])){
            curr += codepointSize(CON_0);
            while(!isUnicodeChar<OPEN_STRVIEW>(&input[curr]) && input[curr] != '0') curr++;
            curr += codepointSize(input[curr]);
            controller.moveToNextChar();
        }else if(isUnicodeChar<CLOSE_STRVIEW>(&input[curr])){
            curr += codepointSize(CLOSE_0);
            if(curr < input.size() && isUnicodeChar<OPEN_STRVIEW>(&input[curr]))
                curr += codepointSize(OPEN_0);
            controller.moveToNextChar();
        }else if(ch == '\n'){
            curr++;
            controller.moveToNextChar();
        }else{
            curr += bytesInCodepoint(ch);
            controller.selectNextChar();
            REQUIRE(controller.selectedText().front() == ch);
            controller.moveToNextChar();
        }
    }

    delete model;
}

TEST_CASE("Convert to Unicode matches export_to_unicode_regression_cases.π", "[typeset][unicode]") {
    std::ifstream infile(utf8Path(BASE_TEST_DIR "/interpreter_scripts/export_to_unicode_regression_cases.π"));
    REQUIRE(infile.is_open());

    std::string line;
    size_t line_num = 0;
    size_t ran_cases = 0;
    while(std::getline(infile, line)){
        ++line_num;
        if(!line.empty() && line.back() == '\r') line.pop_back();
        if(line.empty() || line.front() != '>') continue;

        const auto test_start = line.find(':');
        REQUIRE(test_start != std::string::npos);
        const std::string input = line.substr(1 + test_start);

        REQUIRE(std::getline(infile, line));
        ++line_num;
        if(!line.empty() && line.back() == '\r') line.pop_back();

        static constexpr std::string_view exp_str = "Expected:";
        REQUIRE(line.substr(0, exp_str.size()) == exp_str);
        const std::string expected = line.substr(exp_str.size());

        Typeset::Model* model = Typeset::Model::fromSerial(input);
        Typeset::Controller controller(model);
        controller.selectAll();

        std::string output;
        controller.selection().convertToUnicode(output);
        delete model;

        CAPTURE(line_num, input, expected, output);
        CHECK(output == expected);
        ++ran_cases;
    }

    REQUIRE(ran_cases > 0);
}

TEST_CASE("Typeset Model mutability, undo, and redo work for text and serial constructs", "[typeset][mutability]") {
    Typeset::Model* model = Typeset::Model::fromSerial("");
    Typeset::Controller controller(model);

    controller.insertText("c");
    controller.insertText("a");
    controller.insertText("t");
    CHECK(model->toSerial() == "cat");

    model->undo(controller);
    CHECK(model->toSerial() == "");

    model->redo(controller);
    CHECK(model->toSerial() == "cat");

    controller.backspace();
    controller.insertText("n");
    CHECK(model->toSerial() == "can");

    controller.backspaceWord();
    CHECK(model->toSerial() == "");

    model->undo(controller);
    CHECK(model->toSerial() == "can");

    controller.moveToPrevChar();
    controller.newline();
    CHECK(model->toSerial() == "ca\nn");

    model->undo(controller);
    CHECK(model->toSerial() == "can");

    controller.selectAll();
    controller.insertText("The delta function is: ");
    CHECK(model->toSerial() == "The delta function is: ");

    model->undo(controller);
    CHECK(model->toSerial() == "can");

    model->redo(controller);
    CHECK(model->toSerial() == "The delta function is: ");

    controller.insertSerial("δ(x) = ⁜{2⏴1⏵⏴x = 0⏵⏴0⏵⏴x ≠ 0⏵");
    CHECK(model->toSerial() == "The delta function is: δ(x) = ⁜{2⏴1⏵⏴x = 0⏵⏴0⏵⏴x ≠ 0⏵");

    model->undo(controller);
    model->undo(controller);
    CHECK(model->toSerial() == "can");

    delete model;
}
