#ifndef FORSCAPE_PARSER_H
#define FORSCAPE_PARSER_H

#include "forscape_code_item.h"

namespace Forscape {

class Module;
typedef Module CodeModel;

class Parser {
private:
    CodeModel& code_model;

public:
    Parser(CodeModel& code_model) noexcept;
    void parse();

private:
    size_t index = 0;  // The token (code item) to be processed next
    std::vector<CodeItemIndex> stack;
    std::vector<size_t> stack_frames;
    size_t num_tokens;
    CodeItemType curr;
    bool had_error_since_recovery = false;

    std::vector<CodeItemIndex> stack_open;

    bool hasRemainingTokens() const noexcept;
    bool atEnd() const noexcept;
    CodeItemIndex createNary(CodeItemType type);
    void prepareNary();
    void addNaryChild(CodeItemIndex index);
    CodeItemIndex finishNary(CodeItemIndex index);

    void advance() noexcept;
    bool match(CodeItemType type) noexcept;
    CodeItemType error(LexicalErrorCode code);
    void skipNewlines() noexcept;
    void skipNewline() noexcept;
    void recover() noexcept;

    void registerGrouping(CodeItemIndex left, CodeItemIndex right) noexcept;

    CodeItemIndex checkedStatement() alloc_except;
    CodeItemIndex statement() alloc_except;

    CodeItemIndex ifStatement() alloc_except;
    CodeItemIndex whileStatement() alloc_except;
    CodeItemIndex forStatement() alloc_except;
    CodeItemIndex rangedFor(Typeset::Marker stmt_left, Typeset::Marker paren_left, ParseNode initialiser) alloc_except;
    CodeItemIndex enumStatement() alloc_except;
    CodeItemIndex settingsStatement() alloc_except;
    CodeItemIndex switchStatement() alloc_except;
    CodeItemIndex printStatement() alloc_except;
    CodeItemIndex assertStatement() alloc_except;
    CodeItemIndex blockStatement() alloc_except;
    CodeItemIndex lexicalScopeStatement() alloc_except;
    CodeItemIndex algStatement() alloc_except;
    CodeItemIndex returnStatement() alloc_except;
    CodeItemIndex plotStatement() alloc_except;
    CodeItemIndex importStatement() alloc_except;
    CodeItemIndex fromStatement() alloc_except;
    CodeItemIndex filename() alloc_except;
    CodeItemIndex namespaceStatement() alloc_except; //EVENTUALLY: namespaces don't serve much purpose with modules
    CodeItemIndex unknownsStatement() alloc_except;
    CodeItemIndex classStatement() alloc_except;
    CodeItemIndex mathStatement() alloc_except;
    CodeItemIndex namedLambdaStmt(CodeItemIndex call) alloc_except;
    CodeItemIndex assignment(CodeItemIndex lhs) alloc_except;
    CodeItemIndex expression() alloc_except;
    CodeItemIndex equality(CodeItemIndex lhs) alloc_except;
    CodeItemIndex disjunction() alloc_except;
    CodeItemIndex conjunction() alloc_except;
    CodeItemIndex comparison() alloc_except;
    CodeItemIndex less(CodeItemIndex first, size_t flag) alloc_except;
    CodeItemIndex greater(CodeItemIndex first, size_t flag) alloc_except;
    CodeItemIndex addition() alloc_except;
    CodeItemIndex multiplication() alloc_except;
    CodeItemIndex leftUnary() alloc_except;
    CodeItemIndex implicitMult() alloc_except;
    CodeItemIndex collectImplicitMult(CodeItemIndex n) alloc_except;
    CodeItemIndex call_or_mult(CodeItemIndex n) alloc_except;
    CodeItemIndex rightUnary() alloc_except;
    CodeItemIndex rightUnary(CodeItemIndex n) alloc_except;
    CodeItemIndex primary() alloc_except;
    CodeItemIndex braceGrouping() alloc_except;
    CodeItemIndex parenGrouping() alloc_except;
    CodeItemIndex paramList() alloc_except;
    CodeItemIndex captureList() alloc_except;
    CodeItemIndex grouping(size_t type, CodeItemType close) alloc_except;
    CodeItemIndex set() alloc_except;
    //template<Op basic, Op positive, Op negative> ParseNode setWithSigns() alloc_except;
    //CodeItemIndex generalSet(Op op) alloc_except;
    CodeItemIndex integerRange() alloc_except;
    CodeItemIndex norm() alloc_except;
    CodeItemIndex innerProduct() alloc_except;
    CodeItemIndex integer() alloc_except;
    CodeItemIndex identifier() alloc_except;
    CodeItemIndex identifierFollowOn(CodeItemIndex id) alloc_except;
    CodeItemIndex isolatedIdentifier() alloc_except;
    CodeItemIndex param() alloc_except;
    CodeItemIndex lambda(ParseNode params) alloc_except;
    CodeItemIndex fraction() alloc_except;
    //CodeItemIndex fractionDeriv(const Typeset::Selection& c, Op type, ForscapeTokenType tt) alloc_except;
    CodeItemIndex fractionDefault(const Typeset::Selection& c) alloc_except;
    CodeItemIndex binomial() alloc_except;
    CodeItemIndex superscript(ParseNode lhs, Typeset::Marker left) alloc_except;
    CodeItemIndex subscript(ParseNode lhs, const Typeset::Marker& right) alloc_except;
    CodeItemIndex dualscript(ParseNode lhs) alloc_except;
    template<bool first_arg = false> CodeItemIndex subExpr() alloc_except;
    CodeItemIndex matrix() alloc_except;
    CodeItemIndex cases() alloc_except;
    CodeItemIndex squareRoot() alloc_except;
    CodeItemIndex nRoot() alloc_except;
    CodeItemIndex limit() alloc_except;
    CodeItemIndex indefiniteIntegral() alloc_except;
    CodeItemIndex definiteIntegral() alloc_except;
    //CodeItemIndex oneDim(Op type) alloc_except;
    //CodeItemIndex twoDims(Op type) alloc_except;
    //CodeItemIndex trig(Op type) alloc_except;
    CodeItemIndex log() alloc_except;
    //CodeItemIndex oneArgRequireParen(Op type) alloc_except;
    //CodeItemIndex oneArg(Op type) alloc_except;
    //CodeItemIndex twoArgs(Op type) alloc_except;
    //CodeItemIndex arg() alloc_except;
    //CodeItemIndex big(Op type) alloc_except;
    //CodeItemIndex oneArgConstruct(Op type) alloc_except;
};

}

#endif  // FORSCAPE_SCANNER_H
