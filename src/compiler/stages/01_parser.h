#ifndef FORSCAPE_PARSER_H
#define FORSCAPE_PARSER_H

#include "code_error_types.h"
#include "code_parsenode_ops.h"
#include "forscape_common.h"
#include "forscape_parse_tree.h"
#include "forscape_token.h"
#include "tokentypes_tokentype.h"
#include "typeset_marker.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

class Parser {
private:
    CodeModel& code_model;
    std::vector<Token>& tokens;

public:
    Code::ParseTree* parse_tree;
    Parser(CodeModel& code_model) noexcept;
    void parse(Code::ParseTree& pt);

private:
    size_t index = 0;  // The token (code item) to be processed next
    std::vector<ParseNode> stack;
    std::vector<size_t> stack_frames;
    size_t num_tokens;
    ParseNode error_pending;
    size_t loop_depth;
    bool parsing_dims;

    ParseNode comment;

    Token prev;
    Token current;
    Token next;

    TokenTypes::TokenType currentType() const noexcept;
    TokenTypes::TokenType nextType() const noexcept;
    void advance() noexcept;
    bool peek(TokenTypes::TokenType type) const noexcept;
    bool lookahead(TokenTypes::TokenType type) const noexcept;
    bool match(TokenTypes::TokenType type) noexcept;
    void assertMatch(TokenTypes::TokenType type) noexcept;
    ParseNode expectError(TokenTypes::TokenType type) noexcept;
    void skipNewlines() noexcept;
    void skipNewline() noexcept;
    const Typeset::Selection& selection() const noexcept;
    const Typeset::Selection& selectionPrev() const noexcept;
    Typeset::Construct* construct() const noexcept;
    const Typeset::Marker& lMark() const noexcept;
    const Typeset::Marker& rMark() const noexcept;
    const Typeset::Marker& lMarkPrev() const noexcept;
    const Typeset::Marker& rMarkPrev() const noexcept;
    bool inErrorState() const noexcept;
    bool noErrors() const noexcept;  // DO THIS: delete
    void recover() noexcept;
    ParseNode error(Code::ErrorCode error_code, const Typeset::Selection& sel, bool propogate=true);
    ParseNode error(Code::ErrorCode error_code, bool propogate=true);
    ParseNode promoteError(const Typeset::Selection& sel);
    ParseNode makeTerminalNode(Code::Op type);
    ParseNode terminalAndAdvance(Code::Op type);
    ParseNode leadingComment();
    void parseModuleDocstring();
    ParseNode liftSource(ParseNode pn);

    ParseNode checkedStatement() alloc_except;
    ParseNode statement() alloc_except;
    ParseNode ifStatement() alloc_except;
    ParseNode whileStatement() alloc_except;
    ParseNode forStatement() alloc_except;
    ParseNode rangedFor(Typeset::Marker stmt_left, size_t open_index, ParseNode initialiser) alloc_except;
    ParseNode letStatement() alloc_except;
    ParseNode symbolStatement() alloc_except;
    ParseNode enumStatement() alloc_except;
    ParseNode settingsStatement() alloc_except;
    ParseNode switchStatement() alloc_except;
    ParseNode printStatement() alloc_except;
    ParseNode assertStatement() alloc_except;
    ParseNode blockStatement() alloc_except;
    ParseNode lexicalScopeStatement() alloc_except;
    ParseNode algStatement() alloc_except;
    ParseNode returnStatement() alloc_except;
    ParseNode plotStatement() alloc_except;
    ParseNode importStatement() alloc_except;
    ParseNode fromStatement() alloc_except;
    ParseNode filename() alloc_except;
    ParseNode unknownsStatement() alloc_except;
    ParseNode classStatement() alloc_except;
    ParseNode mathStatement() alloc_except;
    ParseNode namedLambdaStmt(ParseNode call) alloc_except;
    ParseNode assignment(ParseNode lhs) alloc_except;
    ParseNode expression() alloc_except;
    template<Code::Op op, TokenTypes::TokenType token_type, ParseNode(Parser::*fn)(void)>
        ParseNode binary(ParseNode n);
    template<Code::Op op, TokenTypes::TokenType token_type, ParseNode(Parser::*fn)(void)>
        ParseNode nary(ParseNode n);
    ParseNode equality(ParseNode lhs) alloc_except;
    ParseNode disjunction() alloc_except;
    ParseNode conjunction() alloc_except;
    ParseNode comparison() alloc_except;
    ParseNode less(ParseNode first, size_t flag) alloc_except;
    ParseNode greater(ParseNode first, size_t flag) alloc_except;
    ParseNode addition() alloc_except;
    ParseNode multiplication() alloc_except;
    ParseNode leftUnary() alloc_except;
    ParseNode implicitMult() alloc_except;
    ParseNode collectImplicitMult(ParseNode n) alloc_except;
    ParseNode call_or_mult(ParseNode n) alloc_except;
    ParseNode rightUnaryLowPrec() alloc_except;
    ParseNode rightUnaryLowPrec(ParseNode n) alloc_except;
    ParseNode rightUnary() alloc_except;
    ParseNode rightUnary(ParseNode n) alloc_except;
    ParseNode primary() alloc_except;
    ParseNode string() alloc_except;
    ParseNode constructString() alloc_except;
    ParseNode braceGrouping() alloc_except;
    ParseNode parenGrouping() alloc_except;
    ParseNode paramList() alloc_except;
    ParseNode captureList() alloc_except;
    ParseNode grouping(size_t type, TokenTypes::TokenType close) alloc_except;
    ParseNode set() alloc_except;
    template<Code::Op basic, Code::Op positive, Code::Op negative> ParseNode setWithSigns() alloc_except;
    template<bool do_advance=true> ParseNode generalSet(Code::Op op) alloc_except;
    ParseNode integerRange() alloc_except;
    ParseNode norm() alloc_except;
    ParseNode innerProduct() alloc_except;
    ParseNode integer() alloc_except;
    ParseNode identifier() alloc_except;
    ParseNode identifierFollowOn(ParseNode id) alloc_except;
    ParseNode isolatedIdentifier() alloc_except;
    template<bool allow_mutable_default=false> ParseNode param() alloc_except;
    ParseNode lambda(ParseNode params) alloc_except;
    ParseNode fraction() alloc_except;
    ParseNode fractionDeriv(const Typeset::Selection& c, Code::Op type, TokenTypes::TokenType tt) alloc_except;
    ParseNode fractionDefault(const Typeset::Selection& c) alloc_except;
    ParseNode binomial() alloc_except;
    ParseNode superscript(ParseNode lhs, Typeset::Marker left) alloc_except;
    ParseNode subscript(ParseNode lhs, const Typeset::Marker& right) alloc_except;
    ParseNode dualscript(ParseNode lhs) alloc_except;
    template<bool first_arg = false> ParseNode subExpr() alloc_except;
    ParseNode matrix() alloc_except;
    ParseNode cases() alloc_except;
    ParseNode squareRoot() alloc_except;
    ParseNode nRoot() alloc_except;
    ParseNode limit() alloc_except;
    ParseNode indefiniteIntegral() alloc_except;
    ParseNode definiteIntegral() alloc_except;
    ParseNode oneDim(Code::Op type) alloc_except;
    ParseNode twoDims(Code::Op type) alloc_except;
    ParseNode trig(Code::Op type) alloc_except;
    ParseNode log() alloc_except;
    ParseNode oneArgRequireParen(Code::Op type) alloc_except;
    ParseNode oneArg(Code::Op type) alloc_except;
    ParseNode twoArgs(Code::Op type) alloc_except;
    ParseNode arg() alloc_except;
    ParseNode big(Code::Op type) alloc_except;
    ParseNode oneArgConstruct(Code::Op type) alloc_except;

    ParseNode type();
    ParseNode symbolicType();
    ParseNode complexType();
    ParseNode primaryType();
    ParseNode primaryScalarType();
};

}

#endif  // FORSCAPE_SCANNER_H
