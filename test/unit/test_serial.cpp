#include <catch2/catch_test_macros.hpp>

#include "forscape_serial.h"

#include <filesystem>
#include <fstream>
#include <string>

static std::filesystem::path utf8Path(std::string_view p) {
    return std::filesystem::path(
        reinterpret_cast<const char8_t*>(p.data()),
        reinterpret_cast<const char8_t*>(p.data() + p.size()));
}

static void stripCR(std::string& s) {
    if(!s.empty() && s.back() == '\r') s.pop_back();
}

TEST_CASE("Serial specification validates serial_valid.π and rejects serial_malformed.π", "[serial]") {
    std::ifstream good_examples(utf8Path(BASE_TEST_DIR "/interpreter_scripts/serial_valid.π"));
    REQUIRE(good_examples.is_open());

    std::ifstream bad_examples(utf8Path(BASE_TEST_DIR "/interpreter_scripts/serial_malformed.π"));
    REQUIRE(bad_examples.is_open());

    std::string line;
    size_t good_count = 0;
    while(std::getline(good_examples, line)){
        stripCR(line);
        CAPTURE(line);
        CHECK(Forscape::isValidSerial(line));
        ++good_count;
    }
    REQUIRE(good_count > 0);

    size_t bad_count = 0;
    while(std::getline(bad_examples, line)){
        stripCR(line);
        CAPTURE(line);
        CHECK_FALSE(Forscape::isValidSerial(line));
        ++bad_count;
    }
    REQUIRE(bad_count > 0);
}
