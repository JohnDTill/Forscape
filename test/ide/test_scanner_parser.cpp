#include <catch2/catch_test_macros.hpp>

#include "code_parsenode_ops.h"
#include "tokentypes_tokentype.h"
#include "forscape_message.h"
#include "forscape_module.h"
#include "forscape_parse_tree.h"
#include "forscape_project.h"
#include "typeset_model.h"

#include <chrono>
#include <string>
#include <thread>
#include <vector>

using namespace Forscape;
using namespace Forscape::Code;
using namespace Forscape::TokenTypes;

static void waitForCompilation(Project& project) {
    Message msg;
    for(int i = 0; i < 500; ++i){
        while(project.getThreadMessage(msg)){
            if(msg.type == MT_CompilationCompleted) return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

static std::vector<TokenType> scanTypes(const std::string& input) {
    Typeset::Model* model = Typeset::Model::fromSerial(input);
    Project project;
    project.openProject(*model);
    waitForCompilation(project);
    Module* mod = project.getModule(model);
    REQUIRE(mod != nullptr);

    const auto& toks = mod->getTokens();
    std::vector<TokenType> types;
    types.reserve(toks.size());
    for(const Token& tok : toks) types.push_back(tok.type);

    project.clear();
    delete model;
    return types;
}

TEST_CASE("Scanner produces expected token sequences", "[scanner]") {
    CHECK(scanTypes("print(\"Hello world!\") //This is a test") ==
          std::vector<TokenType>{PRINT, LEFTPAREN, STRING, RIGHTPAREN, COMMENT, ENDOFFILE, ENDOFFILE});

    CHECK(scanTypes("x + y = 2.5\n3*x + 2*y = 6\n") ==
          std::vector<TokenType>{
              IDENTIFIER, PLUS, IDENTIFIER, EQUALS, DECIMAL, NEWLINE,
              INTEGER, MULTIPLY, IDENTIFIER, PLUS, INTEGER, MULTIPLY, IDENTIFIER, EQUALS, INTEGER, NEWLINE,
              ENDOFFILE, ENDOFFILE});

    CHECK(scanTypes("x⁜^⏴2⏵") ==
          std::vector<TokenType>{IDENTIFIER, TOKEN_SUPERSCRIPT, INTEGER, ARGCLOSE, ENDOFFILE, ENDOFFILE});

    CHECK(scanTypes("x ∈ ℝ") ==
          std::vector<TokenType>{IDENTIFIER, MEMBER, DOUBLESTRUCK_R, ENDOFFILE, ENDOFFILE});

    CHECK(scanTypes("if is_active { return false; }") ==
          std::vector<TokenType>{IF, IDENTIFIER, LEFTBRACKET, RETURN, FALSELITERAL, SEMICOLON, RIGHTBRACKET, ENDOFFILE, ENDOFFILE});
}

static Op firstStmtOp(const std::string& src) {
    Typeset::Model* model = Typeset::Model::fromSerial(src);
    Project project;
    project.openProject(*model);
    waitForCompilation(project);
    Module* mod = project.getModule(model);
    REQUIRE(mod != nullptr);

    const ParseTree& pt = mod->getParseTree();
    REQUIRE(pt.getOp(pt.root) == OP_BLOCK);
    REQUIRE(pt.getNumArgs(pt.root) >= 1);
    const Op op = pt.getOp(pt.arg(pt.root, 0));

    project.clear();
    delete model;
    return op;
}

static Op firstExprOp(const std::string& src) {
    Typeset::Model* model = Typeset::Model::fromSerial(src);
    Project project;
    project.openProject(*model);
    waitForCompilation(project);
    Module* mod = project.getModule(model);
    REQUIRE(mod != nullptr);

    const ParseTree& pt = mod->getParseTree();
    REQUIRE(pt.getOp(pt.root) == OP_BLOCK);
    REQUIRE(pt.getNumArgs(pt.root) >= 1);
    const ParseNode stmt = pt.arg(pt.root, 0);
    REQUIRE(pt.getOp(stmt) == OP_EXPR_STMT);
    const Op op = pt.getOp(pt.child(stmt));

    project.clear();
    delete model;
    return op;
}

TEST_CASE("Parser builds expected statement and expression AST nodes", "[parser]") {
    CHECK(firstExprOp("2") == OP_INTEGER_LITERAL);
    CHECK(firstExprOp("x") == OP_IDENTIFIER);
    CHECK(firstExprOp("2.2") == OP_DECIMAL_LITERAL);
    CHECK(firstExprOp("2 + 2") == OP_ADDITION);
    CHECK(firstExprOp("2 + 2*1") == OP_ADDITION);
    CHECK(firstExprOp("3x") == OP_IMPLICIT_MULTIPLY);

    CHECK(firstStmtOp("2") == OP_EXPR_STMT);
    CHECK(firstStmtOp("x = 2") == OP_EQUAL);
    CHECK(firstStmtOp("x + y = 2.5") == OP_EQUAL);
    CHECK(firstStmtOp("3x + 2y = 6") == OP_EQUAL);
}
