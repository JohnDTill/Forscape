#include "01_parser.h"

#include <code_parsenode_ops.h>
#include "code_error_types.h"
#include "forscape_code_model.h"
#include <forscape_common.h>
#include <forscape_unicode.h>
#include "typeset_settings.h"

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

using namespace Code;
using namespace TokenTypes;

Parser::Parser(CodeModel& code_model) noexcept
    : code_model(code_model), tokens(code_model.tokens) {}

void Parser::parse(ParseTree& pt) {
    parse_tree = &pt;

    // Reset
    index = 0;
    error_pending = nullptr;
    comment = nullptr;
    parsing_dims = false;
    loop_depth = 0;

    assert(tokens.size() >= 2);
    current = tokens[0];
    next = tokens[1];
    prev = Token();

    // Parse
    parseModuleDocstring();

    parse_tree->prepareNary();
    skipNewlines();
    while (!peek(ENDOFFILE)) {
        parse_tree->addNaryChild(checkedStatement());
        skipNewlines();
    }

    Typeset::Selection c(tokens.front().sel.left, tokens.back().sel.right);
    parse_tree->root = parse_tree->finishNary(OP_BLOCK, c);
}

TokenType Parser::currentType() const noexcept {
    if(inErrorState()) return TokenTypes::SCANNER_ERROR;
    return current.type;
}

TokenType Parser::nextType() const noexcept {
    return next.type;
}

void Parser::advance() noexcept {
    if(currentType() == ENDOFFILE || inErrorState()) return;
    index++;
    prev = current;
    current = next;
    next = tokens[index+1];
}

bool Parser::peek(TokenTypes::TokenType type) const noexcept {
    return type == currentType();
}

bool Parser::lookahead(TokenTypes::TokenType type) const noexcept {
    return type == nextType();
}

bool Parser::match(TokenTypes::TokenType type) noexcept {
    if(peek(type)){
        advance();
        return true;
    }else{
        return false;
    }
}

void Parser::assertMatch(TokenTypes::TokenType type) noexcept {
    assert(peek(type));
    advance();
}

ParseNode Parser::expectError(TokenTypes::TokenType type) noexcept {
    if(inErrorState()) return error_pending;

    ParseNode err = error(EXPECTED_TOKEN);
    code_model.errors.back().flag = type;
    return err;
}

#define CONSUME(type) \
    if(!match(type)) return expectError(type);

#define CONSUME_CONSTRUCT(type, sel) \
    if(!match(type)){ expectError(type); return promoteError(sel); }

#define CONSUME_NARY(type) \
    if(!match(type)){ parse_tree->cancelNary(); return expectError(type); }

#define CONSUME_CONSTRUCT_NARY(type, sel) \
    if(!match(type)){ parse_tree->cancelNary(); expectError(type); return promoteError(sel); }

#define CONSUME_NO_RETURN(type) \
    if(!match(type)) expectError(type);

void Parser::skipNewlines() noexcept {
    if(inErrorState()) return;
    while(currentType() == NEWLINE || currentType() == COMMENT) advance();
}

void Parser::skipNewline() noexcept {
    if(inErrorState()) return;
    if(currentType() == NEWLINE || currentType() == COMMENT) advance();
}

const Typeset::Selection& Parser::selection() const noexcept {
    return current.sel;
}

const Selection& Parser::selectionPrev() const noexcept {
    return prev.sel;
}

Typeset::Construct* Parser::construct() const noexcept {
    return reinterpret_cast<Typeset::Construct*>(current.flag);
}

const Typeset::Marker& Parser::lMark() const noexcept {
    return selection().left;
}

const Typeset::Marker& Parser::rMark() const noexcept {
    return selection().right;
}

const Typeset::Marker& Parser::lMarkPrev() const noexcept {
    return selectionPrev().left;
}

const Typeset::Marker& Parser::rMarkPrev() const noexcept {
    return selectionPrev().right;
}

bool Parser::inErrorState() const noexcept {
    return error_pending != nullptr;
}

bool Parser::noErrors() const noexcept {
    return !inErrorState();
}

void Parser::recover() noexcept {
    while(index + 1 < tokens.size()){
        const TokenType type = tokens[index].type;
        if(type == NEWLINE || type == COMMENT || type == ENDOFFILE) break;
        index++;
    }

    prev = (index > 0) ? tokens[index-1] : Token();
    current = tokens[index];
    next = (index + 1 < tokens.size()) ? tokens[index+1] : tokens.back();

    error_pending = nullptr;
}

ParseNode Parser::error(Code::ErrorCode error_code, const Typeset::Selection& sel, bool propogate) {
    if(inErrorState()) return error_pending;

    if(propogate) code_model.error(sel, error_code);

    error_pending = parse_tree->addError(sel);

    return error_pending;
}

ParseNode Parser::error(ErrorCode error_code, bool propogate) {
    return error(error_code, selection(), propogate);
}

ParseNode Parser::promoteError(const Typeset::Selection& sel) {
    assert(inErrorState());
    error_pending = parse_tree->addError(sel);
    return error_pending;
}

ParseNode Parser::makeTerminalNode(Code::Op type) {
    tokens[index].pn = parse_tree->addTerminal(type, selection());
    return tokens[index].pn;
}

ParseNode Parser::terminalAndAdvance(Code::Op type) {
    ParseNode pn = makeTerminalNode(type);
    advance();
    return pn;
}

ParseNode Parser::leadingComment() {
    if(prev.type != COMMENT) return nullptr;
    const Typeset::Marker comment_end = rMarkPrev();
    assert(index != 0);
    const size_t end = index - 1;
    size_t start = end;
    while(start != 0){
        start--;
        if(tokens[start].type == COMMENT) continue;
        start++;
        break;
    }
    const Typeset::Marker comment_start = tokens[start].sel.left;

    return parse_tree->addTerminal(OP_COMMENT, Typeset::Selection(comment_start, comment_end));
}

void Parser::parseModuleDocstring() {
    if(!match(COMMENT)) return;
    code_model.docstring = selectionPrev().str();

    while(match(COMMENT)){
        code_model.docstring += '\n';
        code_model.docstring += selectionPrev().str();
    }
}

ParseNode Parser::liftSource(ParseNode pn) {
    code_model.liftSource(pn);
    return pn;
}

ParseNode Parser::checkedStatement() alloc_except {
    ParseNode n = statement();
    if(inErrorState()) recover();
    return n;
}

ParseNode Parser::statement() alloc_except {
    skipNewlines();
    comment = leadingComment();

    switch (currentType()) {
        case ALGORITHM: return algStatement();
        case ASSERT: return assertStatement();
        case BREAK: return loop_depth ? terminalAndAdvance(OP_BREAK) : error(BAD_BREAK);
        case CLASS: return classStatement();
        case CONTINUE: return loop_depth ? terminalAndAdvance(OP_CONTINUE) : error(BAD_CONTINUE);
        case ENUM: return enumStatement();
        case FOR: return forStatement();
        case FROM: return fromStatement();
        case IF: return ifStatement();
        case IMPORT: return importStatement();
        case LEFTBRACKET: return lexicalScopeStatement();
        case LET: return letStatement();
        case PLOT: return plotStatement();
        case PRINT: return printStatement();
        case RETURN: return returnStatement();
        case SWITCH: return switchStatement();
        case SYM: return symbolStatement();
        case TOKEN_SETTINGS: return settingsStatement();
        case UNKNOWN: return unknownsStatement();
        case WHILE: return whileStatement();
        default: return mathStatement();
    }
}

ParseNode Parser::ifStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();
    const size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode condition = disjunction();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    ParseNode body = blockStatement();
    if(inErrorState()) return error_pending;
    if(match(ELSE)){
        ParseNode el = blockStatement();
        if(inErrorState()) return error_pending;
        Typeset::Marker right = rMarkPrev();
        Typeset::Selection c(left, right);

        return parse_tree->addNode<3>(OP_IF_ELSE, c, {condition, body, el});
    }else{
        Typeset::Marker right = rMarkPrev();
        Typeset::Selection c(left, right);

        return parse_tree->addNode<2>(OP_IF, c, {condition, body});
    }
}

ParseNode Parser::whileStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();
    const size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode condition = disjunction();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    loop_depth++;
    ParseNode body = blockStatement();
    loop_depth--;
    if(inErrorState()) return error_pending;
    Typeset::Marker right = rMark();
    Typeset::Selection c(left, right);

    return parse_tree->addNode<2>(OP_WHILE, c, {condition, body});
}

ParseNode Parser::forStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();
    const size_t open_index = index;
    if(!match(LEFTPAREN)) return error(EXPECT_LPAREN);
    ParseNode initializer = peek(SEMICOLON) ?
                            makeTerminalNode(OP_BLOCK) :
                            statement();

    if(match(COLON)) return rangedFor(left, index, initializer);
    else CONSUME(SEMICOLON);
    ParseNode condition = peek(SEMICOLON) ?
                          makeTerminalNode(OP_TRUE) :
                          disjunction();
    CONSUME(SEMICOLON);
    ParseNode update = peek(RIGHTPAREN) ?
                       makeTerminalNode(OP_BLOCK) :
                       statement();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    loop_depth++;
    ParseNode body = blockStatement();
    loop_depth--;
    if(inErrorState()) return error_pending;
    Typeset::Marker right = rMark();
    Typeset::Selection c(left, right);

    return parse_tree->addNode<4>(OP_FOR, c, {initializer, condition, update, body});
}

ParseNode Parser::rangedFor(Typeset::Marker stmt_left, size_t open_index, ParseNode initialiser) alloc_except {
    if(parse_tree->getOp(initialiser) != OP_EXPR_STMT)
        return error(BAD_RANGED_FOR_VAR, Typeset::Selection(parse_tree->getSelection(initialiser)));
    initialiser = parse_tree->child(initialiser);
    if(parse_tree->getOp(initialiser) != OP_IDENTIFIER)
        return error(BAD_RANGED_FOR_VAR, Typeset::Selection(parse_tree->getSelection(initialiser)));

    ParseNode collection = expression();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    loop_depth++;
    ParseNode body = blockStatement();
    loop_depth--;
    if(inErrorState()) return error_pending;
    Typeset::Marker stmt_right = rMark();
    Typeset::Selection c(stmt_left, stmt_right);

    return parse_tree->addNode<3>(OP_RANGED_FOR, c, {initialiser, collection, body});
}

ParseNode Parser::letStatement() noexcept {
    advance();
    ParseNode id = isolatedIdentifier();
    ParseNode t = nullptr;
    if(match(MEMBER) || match(COLON))
        t = type();
    CONSUME(LEFTARROW);

    ParseNode pn = parse_tree->addNode<3>(OP_LET, {id, t, expression()});
    if(match(COMMENT)) comment = parse_tree->addTerminal(OP_COMMENT, selectionPrev());
    parse_tree->setCommentNode(id, comment);
    return pn;
}

ParseNode Parser::symbolStatement() alloc_except {
    Typeset::Marker start = lMark();
    advance();
    ParseNode id = isolatedIdentifier();
    ParseNode t = nullptr;
    if(match(MEMBER) || match(COLON))
        t = complexType();

    ParseNode pn = parse_tree->addNode<2>(OP_SYM, Typeset::Selection(start, rMarkPrev()), {id, t});
    if(match(COMMENT)) comment = parse_tree->addTerminal(OP_COMMENT, selectionPrev());
    parse_tree->setCommentNode(id, comment);
    return pn;
}

ParseNode Parser::enumStatement() alloc_except {
    Typeset::Marker start;
    advance();
    ParseNode id = isolatedIdentifier();
    const size_t open_index = index;
    CONSUME(LEFTBRACKET);

    parse_tree->prepareNary();
    parse_tree->addNaryChild(id);

    while(match(NEWLINE));
    while(!match(RIGHTBRACKET) && noErrors()){
        parse_tree->addNaryChild(isolatedIdentifier());
        match(COMMA); //EVENTUALLY: is this necessary?
        while(match(NEWLINE));
    }

    if(prev.type == RIGHTBRACKET){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    Typeset::Marker end = rMarkPrev();

    if(noErrors()){
        return parse_tree->finishNary(OP_ENUM, Typeset::Selection(start, end));
    }else{
        parse_tree->cancelNary();
        return error(EXPECT_CASE);
    }

    //EVENTUALLY:
    // it's fairly trivial to support enums downstream as numbers,
    // but you'll get better mileage to support them as enums
    // enums also have a scoped access, e.g. COLOUR::RED
}

ParseNode Parser::settingsStatement() alloc_except {
    const Typeset::SettingsConstruct* c = debug_cast<const Typeset::SettingsConstruct*>(construct());
    ParseNode pn = terminalAndAdvance(OP_SETTINGS_UPDATE);
    code_model.shared_resources->writeSettings(*c, pn);

    return pn;
}

ParseNode Parser::switchStatement() alloc_except {
    Typeset::Marker start = lMark();
    advance();
    size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode switch_key = disjunction();
    Typeset::Marker cond_r = rMark();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    open_index = index;
    CONSUME(LEFTBRACKET);
    parse_tree->prepareNary();
    parse_tree->addNaryChild(switch_key);
    while(!match(RIGHTBRACKET) && noErrors()){
        switch (currentType()) {
            case CASE:{
                advance();
                ParseNode case_key = disjunction();
                CONSUME_NARY(COLON);
                match(NEWLINE);
                if(peek(CASE) || peek(DEFAULT) || peek(RIGHTBRACKET)){
                    Typeset::Selection sel(parse_tree->getSelection(case_key));
                    ParseNode case_node = parse_tree->addNode<2>(OP_CASE, sel, {case_key, nullptr});
                    parse_tree->addNaryChild(case_node);
                }else{
                    ParseNode case_codepath = blockStatement();
                    ParseNode case_node = parse_tree->addNode<2>(OP_CASE, {case_key, case_codepath});
                    parse_tree->addNaryChild(case_node);
                }
                break;
            }

            case DEFAULT:{
                ParseNode default_label = terminalAndAdvance(OP_DEFAULT);
                CONSUME_NARY(COLON);
                match(NEWLINE);
                if(peek(CASE) || peek(DEFAULT) || peek(RIGHTBRACKET)){
                    Typeset::Selection sel(parse_tree->getSelection(default_label));
                    ParseNode case_node = parse_tree->addNode<2>(OP_DEFAULT, sel, {default_label, nullptr});
                    parse_tree->addNaryChild(case_node);
                }else{
                    ParseNode default_codepath = blockStatement();
                    ParseNode default_node = parse_tree->addNode<2>(OP_DEFAULT, {default_label, default_codepath});
                    parse_tree->addNaryChild(default_node);
                }
                break;
            }

            case NEWLINE:
            case COMMENT:
                advance();
                break;

            default:
                parse_tree->cancelNary();
                return error(EXPECT_CASE);
        }
    }

    if(prev.type == RIGHTBRACKET){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    cond_r = rMarkPrev();

    if(noErrors()){
        return parse_tree->finishNary(OP_SWITCH, Typeset::Selection(start, cond_r));
    }else{
        parse_tree->cancelNary();
        return error(EXPECT_CASE);
    }
}

ParseNode Parser::printStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();
    const size_t open_index = index;
    if(!match(LEFTPAREN)) return error(EXPECT_LPAREN);

    parse_tree->prepareNary();

    do{
        parse_tree->addNaryChild(disjunction());
    } while(noErrors() && match(COMMA));

    CONSUME_NARY(RIGHTPAREN);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->finishNary(OP_PRINT, sel);
}

ParseNode Parser::assertStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();
    const size_t open_index = index;
    if(!match(LEFTPAREN)) return error(EXPECT_LPAREN);
    ParseNode e = disjunction();

    CONSUME(RIGHTPAREN);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->addUnary(OP_ASSERT, sel, e);
}

ParseNode Parser::blockStatement() alloc_except {
    match(NEWLINE);
    if(!peek(LEFTBRACKET)){
        ParseNode pn = statement();
        match(NEWLINE);
        return pn;
    }

    const size_t open_index = index;
    Typeset::Marker left = lMark();
    assertMatch(LEFTBRACKET);
    parse_tree->prepareNary();

    skipNewlines();
    while(noErrors() && !match(RIGHTBRACKET)){
        parse_tree->addNaryChild(statement());
        skipNewlines();
    }

    if(prev.type == RIGHTBRACKET){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    if(inErrorState()){
        parse_tree->cancelNary();
        return error_pending;
    }

    Typeset::Selection sel(left, rMarkPrev());
    return parse_tree->finishNary(OP_BLOCK, sel);
}

ParseNode Parser::lexicalScopeStatement() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    assertMatch(LEFTBRACKET);
    parse_tree->prepareNary();

    skipNewlines();
    while(noErrors() && !match(RIGHTBRACKET)){
        parse_tree->addNaryChild(statement());
        skipNewlines();
    }

    if(prev.type == RIGHTBRACKET){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    if(inErrorState()){
        parse_tree->cancelNary();
        return error_pending;
    }

    Typeset::Selection sel(left, rMarkPrev());
    return parse_tree->finishNary(OP_LEXICAL_SCOPE, sel);
}

ParseNode Parser::algStatement() alloc_except {
    Typeset::Marker left = lMark();
    advance();

    ParseNode id = isolatedIdentifier();
    if(parse_tree->getOp(id) == OP_ERROR) return id;

    if(!peek(LEFTPAREN) && !peek(LEFTBRACE))
        return error(EXPECT_LPAREN);

    if(comment == nullptr && match(COMMENT)){
        // DO THIS: update comment
    }
    parse_tree->setCommentNode(id, comment);

    ParseNode val_captures = match(LEFTBRACE) ? captureList() : nullptr;

    ParseNode ref_upvalues = nullptr;

    CONSUME(LEFTPAREN);
    ParseNode params = paramList();

    ParseNode type_specifier = match(RIGHTARROW) ? type() : nullptr;

    size_t loops_backup = 0;
    std::swap(loops_backup, loop_depth);
    ParseNode body = blockStatement();
    std::swap(loops_backup, loop_depth);
    if(inErrorState()) return error_pending;
    Typeset::Selection sel(left, rMarkPrev());

    return parse_tree->addNode<6>(OP_ALGORITHM, sel, {val_captures, ref_upvalues, params, body, type_specifier, id});
}

ParseNode Parser::returnStatement() alloc_except {
    Typeset::Marker m = lMark();
    advance();
    if(match(NEWLINE) || match(COMMENT)) return parse_tree->addTerminal(OP_RETURN_EMPTY, selectionPrev());
    return parse_tree->addLeftUnary(OP_RETURN, m, disjunction());
}

ParseNode Parser::plotStatement() alloc_except {
    Typeset::Marker m = lMark();
    advance();
    const size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode title = expression();
    CONSUME(COMMA);
    ParseNode x_label = expression();
    CONSUME(COMMA);
    ParseNode x = expression();
    CONSUME(COMMA);
    ParseNode y_label = expression();
    CONSUME(COMMA);
    ParseNode y = expression();
    Typeset::Marker r = rMark();
    CONSUME(RIGHTPAREN);
    Typeset::Selection sel(m, r);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->addNode<5>(OP_PLOT, sel, {title, x_label, x, y_label, y});
}

ParseNode Parser::importStatement() alloc_except {
    const size_t import_index = index;
    const Typeset::Marker left = lMark();
    advance();

    ParseNode file = filename();
    tokens[index-1].pn = file;
    ParseNode alias = match(AS) ? isolatedIdentifier() : nullptr;
    ParseNode import_stmt = parse_tree->addUnary(OP_IMPORT, Typeset::Selection(left, rMarkPrev()), file);
    parse_tree->setNodeRef(import_stmt, alias);
    tokens[import_index].pn = import_stmt;

    return import_stmt;
}

ParseNode Parser::fromStatement() alloc_except {
    const Typeset::Marker left = lMark();
    advance();

    ParseNode file = filename();

    std::vector<size_t> token_indices_to_connect;  // EVENTUALLY: make this global, avoid nested alloc
    token_indices_to_connect.push_back(index);
    if(!match(IMPORT)) return error(UNRECOGNIZED_EXPR);

    parse_tree->prepareNary();
    parse_tree->addNaryChild(file);
    for(;;) {
        if(!peek(IDENTIFIER)){
            Typeset::Marker m = rMarkPrev();
            if(!m.atTextEnd()) m.incrementToNextWord();
            parse_tree->addNaryChild(parse_tree->addTerminal(OP_IDENTIFIER, Typeset::Selection(m, m)));
            parse_tree->addNaryChild(nullptr);
            break;
        }

        ParseNode component = isolatedIdentifier();
        ParseNode alias = nullptr;
        if(match(AS)){
            alias = isolatedIdentifier();
            parse_tree->setOp(component, OP_ACCESSED_VAR);
            parse_tree->setSym(component, nullptr);
        }
        parse_tree->addNaryChild(component);
        parse_tree->addNaryChild(alias);
        token_indices_to_connect.push_back(index);

        if(match(COMMA)) token_indices_to_connect.push_back(index-1);
        else break;
    };

    ParseNode from_import = parse_tree->finishNary(OP_FROM_IMPORT, Typeset::Selection(left, rMarkPrev()));
    for(size_t index : token_indices_to_connect) tokens[index].pn = from_import;

    return from_import;
}

ParseNode Parser::filename() alloc_except {
    if(!peek(FILEPATH)) return error(EXPECTED_FILEPATH);
    Module* module = reinterpret_cast<Module*>(tokens[index].flag);
    ParseNode file = terminalAndAdvance(OP_FILE_REF);

    // Parse node flag set to ModuleSharedResources*
    parse_tree->setModuleId(file, module->module_id);

    return file;
}

ParseNode Parser::unknownsStatement() alloc_except {
    const Typeset::Marker left = lMark();
    advance();
    CONSUME(COLON);
    parse_tree->prepareNary();
    parse_tree->addNaryChild(isolatedIdentifier());
    while(match(COMMA)){
        parse_tree->addNaryChild(isolatedIdentifier());
    }

    ParseNode unknown_list = parse_tree->finishNary(OP_UNKNOWN_LIST, Typeset::Selection(left, rMarkPrev()));

    if(match(MEMBER)){
        parse_tree->setNodeRef(unknown_list, expression());
        parse_tree->setRight(unknown_list, rMarkPrev());
    }

    return unknown_list;
}

ParseNode Parser::classStatement() alloc_except {
    const Typeset::Marker left = lMark();

    advance();
    ParseNode name = isolatedIdentifier();
    ParseNode parents = nullptr;

    if(match(COLON)){
        parse_tree->prepareNary();

        do {
            bool is_private = false;
            if(match(TokenType::PRIVATE)) is_private = true;
            else match(TokenType::PUBLIC);

            ParseNode parent = isolatedIdentifier();
            parse_tree->setParserFlag(parent, is_private);

            parse_tree->addNaryChild(parent);
        } while(match(COMMA));

        parents = parse_tree->finishNary(OP_LIST);
    }

    skipNewline();
    const size_t open_index = index;
    Typeset::Marker bracket_left = lMark();
    CONSUME(LEFTBRACKET);

    if(comment == nullptr && match(COMMENT)){
        // DO THIS: update comment
    }
    parse_tree->setCommentNode(name, comment);

    skipNewlines();

    parse_tree->prepareNary();
    while(noErrors() && !match(RIGHTBRACKET)){
        switch (currentType()) {
            case ALGORITHM:
                parse_tree->addNaryChild(algStatement());
                break;
            case CLASS:
                parse_tree->addNaryChild(classStatement());
                break;
            case ENUM:
                parse_tree->addNaryChild(enumStatement());
                break;
            case TokenType::PRIVATE:
                parse_tree->addNaryChild(terminalAndAdvance(OP_PRIVATE));
                match(COLON);
                break;
            case TokenType::PUBLIC:
                parse_tree->addNaryChild(terminalAndAdvance(OP_PUBLIC));
                match(COLON);
                break;
            default:
                ParseNode member = param<true>();
                parse_tree->addNaryChild(member);
        }

        skipNewlines();
    }

    if(prev.type == RIGHTBRACKET){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    Typeset::Selection sel(bracket_left, rMarkPrev());
    ParseNode member_list = parse_tree->finishNary(OP_LIST, sel);

    return parse_tree->addNode<5>(
        OP_CLASS,
        Typeset::Selection(left, rMarkPrev()),
        {parents, member_list, name});
}

ParseNode Parser::mathStatement() alloc_except {
    ParseNode n = expression();

    switch (currentType()) {
        case DEFEQUALS:
        case EQUALS:
        case EQUIVALENT:
            n = (parse_tree->getOp(n) == OP_CALL && parse_tree->getNumArgs(n) >= 2) ?
                        namedLambdaStmt(n) :
                        equality(n);
            break;
        case LEFTARROW: n = assignment(n); break;
        default: n = parse_tree->addUnary(OP_EXPR_STMT, n);
    }

    if(prev.type == COMMENT) return n;

    switch (currentType()) {
        case NEWLINE:
        case COMMENT:
            advance();
            return n;

        case ARGCLOSE:
        case COLON:
        case SEMICOLON:
        case RIGHTBRACE:
        case RIGHTPAREN:
        case ENDOFFILE:
            return n;

        default:
            #ifndef NDEBUG
            std::cout << "Parsed unrecognised expression " << currentType() << ", " << current.sel.str() << std::endl;
            #endif

            return error(UNRECOGNIZED_EXPR);
    }
}

ParseNode Parser::namedLambdaStmt(ParseNode call) alloc_except {
    assert(parse_tree->getOp(call) == OP_CALL);
    advance();

    ParseNode expr = expression();
    ParseNode body = parse_tree->addUnary(OP_RETURN, expr);

    ParseNode id = parse_tree->arg<0>(call);
    if(parse_tree->getOp(id) == OP_SUBSCRIPT_ACCESS){
        parse_tree->setOp(id, OP_IDENTIFIER);
    }

    ParseNode val_captures = nullptr;
    ParseNode ref_upvalues = nullptr;

    const size_t nargs = parse_tree->getNumArgs(call)-1;
    assert(nargs >= 1);

    //Repurpose the call
    ParseNode params = call;
    for(size_t i = 0; i < nargs; i++){
        ParseNode param = parse_tree->arg(call, i+1);
        Op op = parse_tree->getOp(param);
        if(op == OP_IDENTIFIER){
            parse_tree->setArg(params, i, param);
        }else if(op == OP_EQUAL_TO && parse_tree->getOp(parse_tree->lhs(param)) == OP_IDENTIFIER){
            parse_tree->setOp(param, OP_EQUAL);
            parse_tree->setArg(params, i, param);
        }else{
            parse_tree->setArg(params, i, error(INVALID_PARAMETER, parse_tree->getSelection(param)));
        }
    }
    parse_tree->reduceNumArgs(params, nargs);
    parse_tree->setOp(params, OP_LIST);
    ParseNode left = parse_tree->arg<0>(params);
    parse_tree->setLeft(params, parse_tree->getLeft(left));
    ParseNode right = parse_tree->arg(params, nargs-1);
    parse_tree->setRight(params, parse_tree->getRight(right));

    Typeset::Selection sel(parse_tree->getLeft(id), parse_tree->getRight(body));
    return parse_tree->addNode<6>(OP_ALGORITHM, sel, {val_captures, ref_upvalues, params, body, nullptr, id});
}

ParseNode Parser::assignment(ParseNode lhs) alloc_except {
    advance();
    ParseNode pn = parse_tree->addNode<2>(OP_ASSIGN, {lhs, expression()});
    if(match(COMMENT)) comment = parse_tree->addTerminal(OP_COMMENT, selectionPrev());
    parse_tree->setCommentNode(lhs, comment);
    return pn;
}

ParseNode Parser::expression() alloc_except {
    return addition();
}

template<Code::Op op, TokenTypes::TokenType token_type, ParseNode(Parser::*fn)(void)>
ParseNode Parser::binary(ParseNode lhs) {
    assert(peek(token_type));
    const size_t token_index = index;
    advance();
    const ParseNode rhs = (this->*fn)();

    ParseNode pn = parse_tree->addNode(op, std::array{lhs, rhs});
    tokens[token_index].pn = pn;
    tokens[token_index].flag = token_index;

    return pn;
}

template<Code::Op op, TokenTypes::TokenType token_type, ParseNode(Parser::*fn)(void)>
ParseNode Parser::nary(ParseNode n) {
    parse_tree->prepareNary();
    parse_tree->addNaryChild(n);

    const size_t first_token_index = index;
    size_t last_token_index = NONE;

    do {
        assert(peek(token_type));
        tokens[index].flag = last_token_index;
        last_token_index = index;
        advance();
        parse_tree->addNaryChild((this->*fn)());
    } while(peek(token_type));

    ParseNode pn = parse_tree->finishNary(op);

    tokens[first_token_index].flag = last_token_index;
    tokens[first_token_index].pn = pn;
    for(size_t i = last_token_index; i != first_token_index; i = tokens[i].flag)
        tokens[i].pn = pn;

    return pn;
}

ParseNode Parser::equality(ParseNode lhs) alloc_except {
    ParseNode pn = nary<OP_EQUAL, EQUALS, &Parser::expression>(lhs);
    if(match(COMMENT)) comment = parse_tree->addTerminal(OP_COMMENT, selectionPrev());
    parse_tree->setCommentNode(lhs, comment);

    return pn;
}

ParseNode Parser::disjunction() alloc_except {
    ParseNode n = conjunction();
    if(peek(DISJUNCTION)) n = nary<OP_LOGICAL_OR, DISJUNCTION, &Parser::conjunction>(n);
    return n;
}

ParseNode Parser::conjunction() alloc_except {
    ParseNode n = comparison();
    if(peek(CONJUNCTION)) n = nary<OP_LOGICAL_AND, CONJUNCTION, &Parser::comparison>(n);
    return n;
}

ParseNode Parser::comparison() alloc_except {
    ParseNode n = addition();

    switch (currentType()) {
        case EQUALS: return binary<OP_EQUAL_TO, EQUALS, &Parser::addition>(n);
        case NOTEQUAL: return binary<OP_NOT_EQUAL, NOTEQUAL, &Parser::addition>(n);
        case APPROX: return binary<OP_APPROX, APPROX, &Parser::addition>(n);
        case NOTAPPROX: return binary<OP_NOT_APPROX, NOTAPPROX, &Parser::addition>(n);
        case MEMBER: return binary<OP_IN, MEMBER, &Parser::addition>(n);
        case NOTIN: return binary<OP_NOT_MEMBER, NOTIN, &Parser::addition>(n);
        case SUBSET: return binary<OP_SUBSET, SUBSET, &Parser::addition>(n);
        case SUBSETEQ: return binary<OP_SUBSET_EQ, SUBSETEQ, &Parser::addition>(n);
        case LESS: return less(n, 0);
        case LESSEQUAL: return less(n, 1);
        case GREATER: return greater(n, 0);
        case GREATEREQUAL: return greater(n, 1);
        default: return n;
    }
}

ParseNode Parser::less(ParseNode first, size_t flag) alloc_except {
    const size_t first_token_index = index;
    size_t last_token_index = first_token_index;

    advance();

    parse_tree->prepareNary();
    parse_tree->addNaryChild(first);
    parse_tree->addNaryChild(addition());
    size_t comparisons = 1;

    for(;;){
        if(match(LESSEQUAL)) flag |= (size_t(1) << comparisons);
        else if(!match(LESS)) break;

        tokens[index-1].flag = last_token_index;
        last_token_index = index-1;

        comparisons++;
        assert(comparisons < sizeof(size_t)*8); //EVENTUALLY: report an error to the user

        parse_tree->addNaryChild(addition());
    }

    ParseNode pn = parse_tree->finishNary(OP_LESS);
    parse_tree->setParserFlag(pn, flag);
    tokens[first_token_index].flag = last_token_index;
    tokens[first_token_index].pn = pn;
    for(size_t i = last_token_index; i != first_token_index; i = tokens[i].flag)
        tokens[i].pn = pn;

    return pn;
}

ParseNode Parser::greater(ParseNode first, size_t flag) alloc_except {
    const size_t first_token_index = index;
    size_t last_token_index = first_token_index;

    advance();
    parse_tree->prepareNary();
    parse_tree->addNaryChild(first);
    parse_tree->addNaryChild(addition());
    size_t comparisons = 1;

    for(;;){
        if(match(GREATEREQUAL)) flag |= (size_t(1) << comparisons);
        else if(!match(GREATER)) break;

        tokens[index-1].flag = last_token_index;
        last_token_index = index-1;

        comparisons++;
        assert(comparisons < sizeof(size_t)*8); //EVENTUALLY: report an error to the user

        parse_tree->addNaryChild(addition());
    }

    ParseNode pn = parse_tree->finishNary(OP_GREATER);
    parse_tree->setParserFlag(pn, flag);
    tokens[first_token_index].flag = last_token_index;
    tokens[first_token_index].pn = pn;
    for(size_t i = last_token_index; i != first_token_index; i = tokens[i].flag)
        tokens[i].pn = pn;
    return pn;
}

ParseNode Parser::addition() alloc_except {
    ParseNode n = multiplication();

    for(;;){
        switch (currentType()) {
            case PLUS: n = nary<OP_ADDITION, PLUS, &Parser::multiplication>(n); break;
            case MINUS: n = binary<OP_SUBTRACTION, MINUS, &Parser::multiplication>(n); break;
            case CUP: n = nary<OP_UNION, CUP, &Parser::multiplication>(n); break;
            case CAP: n = nary<OP_INTERSECTION, CAP, &Parser::multiplication>(n); break;
            default: return n;
        }
    }
}

ParseNode Parser::multiplication() alloc_except {
    ParseNode n = leftUnary();

    for(;;){
        switch (currentType()) {
            case MULTIPLY: n = nary<OP_MULTIPLICATION, MULTIPLY, &Parser::leftUnary>(n); break;
            case DIVIDE: n = binary<OP_DIVIDE, DIVIDE, &Parser::leftUnary>(n); break;
            case FORWARDSLASH: n = binary<OP_FORWARDSLASH, FORWARDSLASH, &Parser::leftUnary>(n); break;
            case BACKSLASH: n = binary<OP_BACKSLASH, BACKSLASH, &Parser::leftUnary>(n); break;
            case TIMES: if(parsing_dims) return n; else n = nary<OP_CROSS, TIMES, &Parser::leftUnary>(n); break;
            case DOTPRODUCT: n = nary<OP_DOT, DOTPRODUCT, &Parser::leftUnary>(n); break;
            case PERCENT: n = binary<OP_MODULUS, PERCENT, &Parser::leftUnary>(n); break;
            case OUTERPRODUCT: advance(); n = parse_tree->addNode<2>(OP_OUTER_PRODUCT, {n, leftUnary()}); break;
            case ODOT: advance(); n = parse_tree->addNode<2>(OP_ODOT, {n, leftUnary()}); break;
            case OCIRC: advance(); n = parse_tree->addNode<2>(OP_COMPOSITION, {n, leftUnary()}); break;
            default: return n;
        }
    }
}

ParseNode Parser::leftUnary() alloc_except {
    switch (currentType()) {
        case MINUS:{
            Typeset::Marker m = lMark();
            const size_t token_index = index;
            advance();
            ParseNode pn = parse_tree->addLeftUnary(OP_UNARY_MINUS, m, implicitMult());
            tokens[token_index].pn = pn;
            return pn;
        }
        case NOT:{
            Typeset::Marker m = lMark();
            const size_t token_index = index;
            advance();
            ParseNode pn = parse_tree->addLeftUnary(OP_LOGICAL_NOT, m, implicitMult());
            tokens[token_index].pn = pn;
            return pn;
        }
        case POUND:{
            Typeset::Marker m = lMark();
            const size_t token_index = index;
            advance();
            ParseNode pn = parse_tree->addLeftUnary(OP_CARDINALITY, m, implicitMult());
            tokens[token_index].pn = pn;
            return pn;
        }
        case NABLA:{
            Typeset::Marker m = lMark();
            advance();
            switch (currentType()) {
                case DOTPRODUCT: advance(); return parse_tree->addLeftUnary(OP_DIVERGENCE, m, implicitMult());
                case TIMES: advance(); return parse_tree->addLeftUnary(OP_CURL, m, implicitMult());
                default: return parse_tree->addLeftUnary(OP_GRADIENT, m, implicitMult());
            }
        }
        default: return implicitMult();
    }
}

ParseNode Parser::implicitMult() alloc_except {
    ParseNode n = rightUnaryLowPrec();

    switch (currentType()) {
        FORSCAPE_IMPLICIT_MULT_TOKENS
        case LEFTPAREN:{
            ParseNode pn = collectImplicitMult(n);
            return parse_tree->getNumArgs(pn) != 1 ? pn : parse_tree->child(pn);
        }
        case INTEGER:
        case INTEGERSCIENTIFICNODECIMAL:
        case RATIONALSCIENTIFICNODECIMAL:
        case DECIMAL:
        case DECIMALSCIENTIFIC:
            return error(TRAILING_CONSTANT);
        default: return n;
    }
}

ParseNode Parser::collectImplicitMult(ParseNode n) alloc_except {
    parse_tree->prepareNary();
    parse_tree->addNaryChild(n);

    for(;;){
        if(!noErrors()){
            parse_tree->cancelNary();
            return n; //EVENTUALLY: this is probably the wrong response
        }

        switch (currentType()) {
            FORSCAPE_IMPLICIT_MULT_TOKENS
                parse_tree->addNaryChild(rightUnaryLowPrec());
                break;
            case LEFTPAREN:
                parse_tree->addNaryChild( call_or_mult(parse_tree->popNaryChild()) );
                break;
            case INTEGER:
            case INTEGERSCIENTIFICNODECIMAL:
            case RATIONALSCIENTIFICNODECIMAL:
            case DECIMAL:
            case DECIMALSCIENTIFIC:
                return error(TRAILING_CONSTANT);
            default:
                return parse_tree->finishNary(OP_IMPLICIT_MULTIPLY);
        }
    }
}

ParseNode Parser::call_or_mult(ParseNode n) alloc_except {
    const size_t open_index = index;
    advance();

    if(match(RIGHTPAREN)){
        const Typeset::Marker right = rMarkPrev();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return rightUnaryLowPrec(parse_tree->addRightUnary(OP_CALL, right, n));
    }

    ParseNode parenthetical = disjunction();
    if(match(RIGHTPAREN)){
        const Typeset::Marker right = rMarkPrev();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        Typeset::Selection paren_sel(tokens[open_index].sel.left, right);
        ParseNode grouped = parse_tree->addUnary(OP_GROUP_PAREN, paren_sel, parenthetical);
        ParseNode post_high_prec = rightUnaryLowPrec(grouped);
        if(post_high_prec == grouped){
            Typeset::Selection sel(parse_tree->getLeft(n), right);
            return parse_tree->addNode<2>(OP_CALL, sel, {n, parenthetical});
        }

        Typeset::Selection sel(parse_tree->getLeft(n), parse_tree->getRight(post_high_prec));
        return parse_tree->addNode<2>(OP_AMBIGUOUS_PARENTHETICAL, sel, {n, post_high_prec});
    }

    parse_tree->prepareNary();
    parse_tree->addNaryChild(n);
    parse_tree->addNaryChild(parenthetical);

    while(!match(RIGHTPAREN) && noErrors()){
        CONSUME_NARY(COMMA);
        parse_tree->addNaryChild(disjunction());
    }

    if(prev.type == RIGHTPAREN){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    if(inErrorState()){
        parse_tree->cancelNary();
        return error_pending;
    }

    //EVENTUALLY:
    //  Check if the user is typing here
    //  If so, display a tooltip with the function parameters
    //  This depends on doing the work to resolve the called function, despite errors

    const Typeset::Marker right = rMarkPrev();
    return rightUnaryLowPrec(parse_tree->finishNary(OP_CALL, Typeset::Selection(parse_tree->getLeft(n), right)));
}

ParseNode Parser::rightUnaryLowPrec() noexcept {
    return rightUnaryLowPrec(rightUnary());
}

ParseNode Parser::rightUnaryLowPrec(ParseNode n) noexcept {
    n = rightUnary(n);

    for(;;){
        switch (currentType()) {
            case EXCLAM:{
                Typeset::Marker m = rMark();
                ParseNode pn = parse_tree->addRightUnary(OP_FACTORIAL, m, n);
                tokens[index].pn = pn;
                advance();
                return pn;
            }
            case CARET: return binary<OP_POWER, CARET, &Parser::implicitMult>(n);
            case PERIOD: {
                const size_t dot_index = index;
                advance();
                if(!peek(IDENTIFIER)){
                    const Typeset::Marker m = rMarkPrev();
                    ParseNode blank = parse_tree->addError(Typeset::Selection(m, m));
                    n = parse_tree->addNode<2>(OP_SCOPE_ACCESS, {n, blank});
                }else{
                    ParseNode field = rightUnary();
                    code_model.liftSourcePhrase(field);  // DO THIS: make robust to phrases
                    parse_tree->setOp(field, OP_ACCESSED_VAR);
                    parse_tree->setSym(field, nullptr);
                    n = parse_tree->addNode<2>(OP_SCOPE_ACCESS, {n, field});
                }
                tokens[dot_index].pn = n;
                break;
            }
            default: return n;
        }
    }
}

ParseNode Parser::rightUnary() alloc_except {
    return rightUnary(primary());
}

ParseNode Parser::rightUnary(ParseNode n) alloc_except {
    for(;;){
        switch (currentType()) {
            case TOKEN_SUPERSCRIPT: n = superscript(n, parse_tree->getLeft(n)); break;
            case TOKEN_SUBSCRIPT: n = subscript(n, rMark()); break;
            case TOKEN_DUALSCRIPT: n = dualscript(n); break;
            default: return n;
        }
    }
}

ParseNode Parser::primary() alloc_except {
    switch (currentType()) {
        case INTEGER: return integer();
        case INTEGERSCIENTIFICNODECIMAL: return liftSource(terminalAndAdvance(OP_INTEGER_SCIENTIFIC_LITERAL));
        case DECIMAL: return liftSource(terminalAndAdvance(OP_DECIMAL_LITERAL));
        case DECIMALSCIENTIFIC: return liftSource(terminalAndAdvance(OP_RATIONAL_SCIENTIFIC_LITERAL));
        case IDENTIFIER: return identifier();
        case STRING: return string();
        case CONSTRUCTSTRING: return constructString();
        case DOUBLESTRUCK_R: return setWithSigns<OP_REALS, OP_POSITIVE_REALS, OP_NEGATIVE_REALS>();
        case DOUBLESTRUCK_Q: return setWithSigns<OP_RATIONALS, OP_POSITIVE_RATIONALS, OP_NEGATIVE_RATIONALS>();
        case DOUBLESTRUCK_Z: return generalSet(OP_INTEGERS);
        case DOUBLESTRUCK_N: return generalSet(OP_NATURALS);
        case DOUBLESTRUCK_C: return generalSet(OP_COMPLEX_NUMS);
        case DOUBLESTRUCK_B: return generalSet(OP_BOOLEANS);
        case DOUBLESTRUCK_P: return generalSet(OP_PRIMES);
        case DOUBLESTRUCK_H: advance(); return parse_tree->addTerminal(OP_QUATERNIONS, selectionPrev());
        case DOUBLESTRUCK_F: advance(); return parse_tree->addTerminal(OP_FLOATS, selectionPrev());
        case SPECIALORTHOGONAL: return oneArgRequireParen(OP_SPECIAL_ORTHOGONAL);

        //Value literal
        case INFTY: return terminalAndAdvance(OP_INFTY);
        case EMPTYSET: return terminalAndAdvance(OP_EMPTY_SET);
        case TRUELITERAL: return terminalAndAdvance(OP_TRUE);
        case FALSELITERAL: return terminalAndAdvance(OP_FALSE);
        case UNDEFINED: return terminalAndAdvance(OP_UNDEFINED);

        //EVENTUALLY: how do units work?
        //case DEGREE: return terminalAndAdvance(OP_DEGREES);
        case POUNDSTERLING: return terminalAndAdvance(OP_CURRENCY_POUNDS);
        case EURO: return terminalAndAdvance(OP_CURRENCY_EUROS);
        case DOLLAR: return terminalAndAdvance(OP_CURRENCY_DOLLARS);

        //Grouping
        case LEFTPAREN: return parenGrouping();
        case LEFTBRACE: return braceGrouping();
        case LEFTCEIL: return grouping(OP_CEIL, RIGHTCEIL);
        case LEFTFLOOR: return grouping(OP_FLOOR, RIGHTFLOOR);
        case BAR: return grouping(OP_ABS, BAR);
        case DOUBLEBAR: return norm();
        case LEFTANGLE: return innerProduct();
        case LEFTBRACKET: return set();
        case LEFTDOUBLEBRACE: return integerRange();

        //Constructs
        case TOKEN_FRACTION: return fraction();
        case TOKEN_BINOMIAL: return binomial();
        case TOKEN_MATRIX: return matrix();
        case TOKEN_CASES: return cases();
        case TOKEN_SQRT: return squareRoot();
        case TOKEN_NRT: return nRoot();
        case TOKEN_LIMIT: return limit();
        case TOKEN_INTEGRAL0: return indefiniteIntegral();
        case TOKEN_INTEGRAL2: return definiteIntegral();

        case TOKEN_BIGSUM0:
        case TOKEN_BIGSUM1:
        case TOKEN_BIGPROD0:
        case TOKEN_BIGPROD1:
        case TOKEN_BIGCOPROD0:
        case TOKEN_BIGCOPROD1:
            return error(EMPTY_BIG_SYMBOL);

        case TOKEN_BIGSUM2: return big(OP_SUMMATION);
        case TOKEN_BIGPROD2: return big(OP_PRODUCT);

        case TOKEN_ACCENTHAT: return oneArgConstruct(OP_ACCENT_HAT);
        case TOKEN_ACCENTBAR: return oneArgConstruct(OP_ACCENT_BAR);

        //Keyword funcs
        case SGN: return oneArg(OP_SIGN_FUNCTION);
        case LENGTH: return oneArg(OP_LENGTH);
        case ROWS: return oneArg(OP_ROWS);
        case COLS: return oneArg(OP_COLS);
        case SIN: return trig(OP_SINE);
        case COS: return trig(OP_COSINE);
        case TAN: return trig(OP_TANGENT);
        case ARCSIN: return trig(OP_ARCSINE);
        case ARCCOS: return trig(OP_ARCCOSINE);
        case ARCTAN: return trig(OP_ARCTANGENT);
        case ARCTAN2: return twoArgs(OP_ARCTANGENT2);
        case CSC: return trig(OP_COSECANT);
        case SEC: return trig(OP_SECANT);
        case COT: return trig(OP_COTANGENT);
        case ARCCSC: return trig(OP_ARCCOSECANT);
        case ARCSEC: return trig(OP_ARCSECANT);
        case ARCCOT: return trig(OP_ARCCOTANGENT);
        case SINH: return trig(OP_HYPERBOLIC_SINE);
        case COSH: return trig(OP_HYPERBOLIC_COSINE);
        case TANH: return trig(OP_HYPERBOLIC_TANGENT);
        case ARCSINH: return trig(OP_HYPERBOLIC_ARCSINE);
        case ARCCOSH: return trig(OP_HYPERBOLIC_ARCCOSINE);
        case ARCTANH: return trig(OP_HYPERBOLIC_ARCTANGENT);
        case CSCH: return trig(OP_HYPERBOLIC_COSECANT);
        case SECH: return trig(OP_HYPERBOLIC_SECANT);
        case COTH: return trig(OP_HYPERBOLIC_COTANGENT);
        case ARCCSCH: return trig(OP_HYPERBOLIC_ARCCOSECANT);
        case ARCSECH: return trig(OP_HYPERBOLIC_ARCSECANT);
        case ARCCOTH: return trig(OP_HYPERBOLIC_ARCCOTANGENT);
        case EXP: return oneArg(OP_EXP);
        case NATURALLOG: return oneArg(OP_NATURAL_LOG);
        case LOG: return log();
        case ERRORFUNCTION: return oneArg(OP_ERROR_FUNCTION);
        case COMPERRFUNC: return oneArg(OP_COMP_ERR_FUNC);

        case ARGCLOSE: return error(EXPECTED_PRIMARY, Typeset::Selection(rMarkPrev(), rMarkPrev()));

        default:
            return error(EXPECTED_PRIMARY);
    }
}

ParseNode Parser::string() alloc_except {
    ParseNode pn = terminalAndAdvance(OP_STRING);
    liftSource(pn);
    return pn;
}

ParseNode Parser::constructString() noexcept {
    ParseNode pn = terminalAndAdvance(OP_STRING);
    code_model.liftSourcePhrase(pn);
    return pn;
}

ParseNode Parser::braceGrouping() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    if(peek(RIGHTBRACE)){
        //It's an empty list
        Typeset::Marker right = rMark();
        Typeset::Selection sel(left, right);
        advance();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return parse_tree->addTerminal(OP_LIST, sel);
    }

    ParseNode nested = disjunction();
    if(peek(RIGHTBRACE)){
        //Bracket expression
        Typeset::Marker right = rMark();
        Typeset::Selection sel(left, right);
        advance();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return parse_tree->addUnary(OP_GROUP_BRACKET, sel, nested);
    }

    CONSUME(COMMA);

    ParseNode end = disjunction();

    //It's a list
    if(match(COMMA)){
        parse_tree->prepareNary();
        parse_tree->addNaryChild(nested);
        parse_tree->addNaryChild(end);
        do { parse_tree->addNaryChild(disjunction()); } while(match(COMMA));

        CONSUME_NARY(RIGHTBRACE);
        Typeset::Selection sel(left, rMarkPrev());

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return parse_tree->finishNary(OP_LIST, sel);
    }else{
        //It's an interval
        Typeset::Marker right = rMark();

        Op op = OP_INTERVAL_CLOSE_CLOSE;
        if(match(RIGHTPAREN)) op = OP_INTERVAL_CLOSE_OPEN;
        else CONSUME(RIGHTBRACE);

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        Typeset::Selection sel(left, right);

        return parse_tree->addNode<2>(op, sel, {nested, end});
    }
}

ParseNode Parser::parenGrouping() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    match(NEWLINE);
    ParseNode nested = disjunction();
    if(peek(RIGHTPAREN)){
        Typeset::Marker right = rMark();
        Typeset::Selection sel(left, right);
        advance();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        if(peek(MAPSTO)){
            return lambda(parse_tree->addUnary(OP_LIST, sel, nested));
        }else{
            ParseNode pn = parse_tree->addUnary(OP_GROUP_PAREN, sel, nested);
            tokens[open_index].pn = tokens[index-1].pn = pn;
            return pn;
        }
    }

    parse_tree->prepareNary();
    parse_tree->addNaryChild(nested);
    do{
        CONSUME_NARY(COMMA);
        match(NEWLINE);
        parse_tree->addNaryChild(disjunction());
        match(NEWLINE);

        if(match(RIGHTBRACE)){
            // Link grouping
            tokens[open_index].flag = index-1;
            tokens[index-1].flag = open_index;

            Typeset::Selection sel(left, rMarkPrev());
            ParseNode list = parse_tree->finishNary(OP_INTERVAL_OPEN_CLOSE, sel);

            return parse_tree->getNumArgs(list) == 2 ? list : error(EXPECTED_TWO_ELEMENTS_IN_INTERVAL, selectionPrev());
        }
    } while(!peek(RIGHTPAREN) && noErrors());
    if(inErrorState()){
        parse_tree->cancelNary();
        return error_pending;
    }
    Typeset::Selection sel(left, rMark());

    if(prev.type == RIGHTPAREN){
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;
    }

    if(noErrors()) advance();

    ParseNode list = parse_tree->finishNary(OP_LIST, sel);

    return peek(MAPSTO) ? lambda(list) : list;
}

ParseNode Parser::paramList() alloc_except {
    const size_t open_index = index-1;
    Typeset::Marker left = lMarkPrev();

    // Check for empty parameter list
    if(peek(RIGHTPAREN)){
        Typeset::Selection sel(left, rMark());
        advance();

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return parse_tree->addTerminal(OP_LIST, sel);
    }

    match(NEWLINE);

    parse_tree->prepareNary();
    ParseNode p = param();
    parse_tree->addNaryChild(p);
    while(match(COMMA) && noErrors()){
        if(peek(COMMENT)){
            ParseNode comment = parse_tree->addTerminal(OP_COMMENT, selection());
            parse_tree->setCommentNode(p, comment);
            advance();
            CONSUME(NEWLINE);
        }
        match(NEWLINE);
        p = param();
        parse_tree->addNaryChild(p);
        match(NEWLINE);
    }
    if(peek(COMMENT)){
        ParseNode comment = parse_tree->addTerminal(OP_COMMENT, selection());
        parse_tree->setCommentNode(p, comment);
        advance();
        CONSUME_NARY(NEWLINE);
    }
    CONSUME_NARY(RIGHTPAREN);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->finishNary(OP_LIST, sel);
}

ParseNode Parser::captureList() alloc_except {
    const size_t open_index = index-1;
    Typeset::Marker left = lMarkPrev();

    parse_tree->prepareNary();
    do{
        match(NEWLINE);
        parse_tree->addNaryChild(isolatedIdentifier());
        match(NEWLINE);
    } while(match(COMMA) && noErrors());
    CONSUME_NARY(RIGHTBRACE);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->finishNary(OP_LIST, sel);
}

ParseNode Parser::grouping(size_t type, TokenType close) alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    ParseNode nested = disjunction();
    if(match(close)){
        Typeset::Selection sel(left, rMarkPrev());
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        ParseNode pn = parse_tree->addUnary(type, sel, nested);
        tokens[open_index].pn = tokens[index-1].pn = pn;

        return pn;
    }else{
        return error(EXPECT_GROUPING_CLOSE);
    }
}

ParseNode Parser::set() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    if(match(RIGHTBRACKET)){
        Typeset::Selection sel(left, rMarkPrev());
        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        return parse_tree->addTerminal(OP_EMPTY_SET, sel);
    }

    ParseNode first_element = comparison();

    if(match(BAR) || match(COLON)){
        //Set builder notation
        ParseNode predicate = disjunction();
        CONSUME(RIGHTBRACKET);

        // Link grouping
        // DO THIS: include the separator?
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        Typeset::Selection sel(left, rMarkPrev());
        return parse_tree->addNode<2>(OP_SET_BUILDER, sel, {first_element, predicate});
    }else{
        //Enumerated set
        parse_tree->prepareNary();
        parse_tree->addNaryChild(first_element);

        while(!match(RIGHTBRACKET) && noErrors()){
            CONSUME_NARY(COMMA);
            parse_tree->addNaryChild(expression());
        }

        if(prev.type == RIGHTBRACKET){
            // Link grouping
            // DO THIS: include the separator?
            tokens[open_index].flag = index-1;
            tokens[index-1].flag = open_index;
        }

        if(inErrorState()){
            parse_tree->cancelNary();
            return error_pending;
        }

        Typeset::Selection sel(left, rMarkPrev());
        return parse_tree->finishNary(OP_SET_ENUMERATED, sel);
    }
}

template<Op basic, Op positive, Op negative>
ParseNode Parser::setWithSigns() alloc_except {
    advance();
    if(!match(TOKEN_SUPERSCRIPT)) return parse_tree->addTerminal(basic, selectionPrev());

    Typeset::Marker left = lMarkPrev();

    switch (currentType()) {
        case PLUS:
            advance();
            CONSUME(ARGCLOSE);
            return parse_tree->addTerminal(positive, Typeset::Selection(left, rMarkPrev()));

        case MINUS:
            if(!lookahead(ARGCLOSE)) break;
            advance();
            advance();
            return parse_tree->addTerminal(negative, Typeset::Selection(left, rMarkPrev()));

        default: break;
    }

    ParseNode pn;

    parsing_dims = true;
    ParseNode dim1 = expression();
    if(match(ARGCLOSE)){
        pn = parse_tree->addUnary(basic, Typeset::Selection(left, rMarkPrev()), dim1);
    }else{
        CONSUME(TIMES);
        ParseNode dim2 = expression();
        CONSUME(ARGCLOSE);
        pn = parse_tree->addNode<2>(basic, Typeset::Selection(left, rMarkPrev()), {dim1, dim2});
    }
    parsing_dims = false;

    return pn;
}

template<bool do_advance>
ParseNode Parser::generalSet(Op op) alloc_except {
    if(do_advance) advance();
    if(!match(TOKEN_SUPERSCRIPT)) return parse_tree->addTerminal(op, selectionPrev());

    Typeset::Marker left = lMarkPrev();

    ParseNode pn;

    parsing_dims = true;
    ParseNode dim1 = expression();
    if(match(ARGCLOSE)){
        pn = parse_tree->addUnary(op, Typeset::Selection(left, rMarkPrev()), dim1);
    }else{
        CONSUME(TIMES);
        ParseNode dim2 = expression();
        CONSUME(ARGCLOSE);
        pn = parse_tree->addNode<2>(op, Typeset::Selection(left, rMarkPrev()), {dim1, dim2});
    }
    parsing_dims = false;

    return pn;
}

Forscape::ParseNode Forscape::Parser::integerRange() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    ParseNode start = expression();
    CONSUME(COMMA);
    ParseNode end = expression();
    CONSUME(RIGHTDOUBLEBRACE);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->addNode<2>(OP_INTERVAL_INTEGER, sel, {start, end});
}

ParseNode Parser::norm() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    ParseNode nested = expression();
    const size_t close_index = index;
    CONSUME(DOUBLEBAR);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    tokens[open_index].flag = close_index;
    tokens[close_index].flag = open_index;

    ParseNode pn = nullptr;
    if(match(TOKEN_SUBSCRIPT)){
        Typeset::Marker right = rMarkPrev();
        Typeset::Selection s(left, right);
        if(match(INFTY)){
            CONSUME(ARGCLOSE);
            pn = parse_tree->addUnary(OP_NORM_INFTY, s, nested);
        }else if(peek(INTEGER) && rMark().index - lMark().index == 1){
            if(lMark().charRight() == 1){
                advance();
                CONSUME(ARGCLOSE);
                pn = parse_tree->addUnary(OP_NORM_1, s, nested);
            }else if(lMark().charRight() == 2){
                advance();
                CONSUME(ARGCLOSE);
                pn = parse_tree->addUnary(OP_NORM, s, nested);
            }
        }

        if(pn == nullptr){
            ParseNode e = expression();
            CONSUME(ARGCLOSE);
            pn = parse_tree->addNode<2>(OP_NORM_p, s, {nested, e});
        }
    }else{
        pn = parse_tree->addUnary(OP_NORM, sel, nested);
    }

    tokens[open_index].pn = tokens[close_index].pn = pn;

    return pn;
}

ParseNode Parser::innerProduct() alloc_except {
    const size_t open_index = index;
    Typeset::Marker left = lMark();
    advance();
    ParseNode lhs = expression();
    if(!match(COMMA)) CONSUME(BAR);
    ParseNode rhs = expression();
    if(!match(RIGHTANGLE)) return error(EXPECT_RANGLE);
    Typeset::Selection sel(left, rMarkPrev());

    // Link grouping
    // DO THIS: should the separator be included?
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->addNode<2>(OP_INNER_PRODUCT, sel, {lhs, rhs});
}

ParseNode Parser::integer() alloc_except {
    const Typeset::Selection sel = selection();

    ParseNode n = terminalAndAdvance(OP_INTEGER_LITERAL);

    switch (currentType()) {
        case TOKEN_SUBSCRIPT:{
            if(sel.strView() == "0")
                return twoDims(OP_ZERO_MATRIX);
            else if(sel.strView() == "1")
                return twoDims(OP_ONES_MATRIX);
            else return error(INTEGER_SUBSCRIPT);
        }
        default:
            code_model.liftSource(n);
            return n;
    }
}

ParseNode Parser::identifier() alloc_except {
    ParseNode id = terminalAndAdvance(OP_IDENTIFIER);
    tokens[index-1].pn = id;
    return identifierFollowOn(id);
}

ParseNode Parser::identifierFollowOn(ParseNode id) alloc_except {
    switch (currentType()) {
        case MAPSTO: return lambda(parse_tree->addUnary(OP_LIST, id));
        case TOKEN_SUBSCRIPT:
            if(parse_tree->str(id) == "e"){
                return oneDim(OP_UNIT_VECTOR_AUTOSIZE);
            }else if(parse_tree->str(id) == "I" && noErrors()){
                size_t index_backup = index;
                ParseNode pn = twoDims(OP_IDENTITY_MATRIX);
                if(noErrors()){
                    return pn;
                }
                index = index_backup;
            }

            return id;
        case TOKEN_SUPERSCRIPT:
            if(lookahead(MULTIPLY)){
                advance();
                advance();
                parse_tree->setRight(id, rMark());
                code_model.fixSubIdDocMap(id);
                CONSUME(ARGCLOSE);
                return identifierFollowOn(id);
            }
            return id;
        case TOKEN_DUALSCRIPT:
            if(parse_tree->str(id) == "e"){
                Typeset::Selection c(lMarkPrev(), rMark());
                advance();
                parsing_dims = true;
                ParseNode dim0 = expression();
                if(!match(TIMES)) return error(UNRECOGNIZED_EXPR, Typeset::Selection(rMarkPrev(), rMarkPrev()));
                ParseNode dim1 = expression();
                if(!match(ARGCLOSE)) return error(UNRECOGNIZED_EXPR, Typeset::Selection(rMarkPrev(), rMarkPrev()));
                ParseNode elem = expression();
                if(!match(ARGCLOSE)) return error(UNRECOGNIZED_EXPR, Typeset::Selection(rMarkPrev(), rMarkPrev()));
                ParseNode n = parse_tree->addNode<3>(OP_UNIT_VECTOR, c, {elem, dim0, dim1});
                parsing_dims = false;
                return n;
            }
            return id;
        default:
            return id;
    }
}

ParseNode Parser::isolatedIdentifier() alloc_except {
    if(!peek(IDENTIFIER)) return error(EXPECTED_IDENTIFIER);
    ParseNode id = terminalAndAdvance(OP_IDENTIFIER);
    tokens[index-1].pn = id;
    switch (currentType()) {
        case TOKEN_SUBSCRIPT:
            advance();
            if((match(IDENTIFIER) || match(INTEGER)) && match(ARGCLOSE)){
                parse_tree->setRight(id, rMarkPrev());
                return id;
            }else{
                return error(INVALID_PARAMETER);
            }
        case TOKEN_SUPERSCRIPT:
            advance();
            if((match(IDENTIFIER) || match(MULTIPLY)) && match(ARGCLOSE)){
                parse_tree->setRight(id, rMarkPrev());
                return id;
            }else{
                return error(INVALID_PARAMETER);
            }
        default:
            return id;
    }
}

template<bool allow_mutable_default>
ParseNode Parser::param() alloc_except {
    ParseNode param_node = isolatedIdentifier();

    // Type specifier
    if(match(COLON) || match(MEMBER))
        param_node = parse_tree->addNode<2>(OP_IN, {param_node, expression()});

    // Default value
    if(match(EQUALS))
        param_node = parse_tree->addNode<2>(OP_EQUAL, {param_node, expression()});
    else if(allow_mutable_default && match(LEFTARROW))
        param_node = parse_tree->addNode<2>(OP_ASSIGN, {param_node, expression()});

    return param_node;
}

ParseNode Parser::lambda(ParseNode params) alloc_except {
    advance();

    Typeset::Marker left = parse_tree->getLeft(params);

    ParseNode capture_list = nullptr;
    ParseNode referenced_upvalues = nullptr;
    ParseNode e = expression();
    if(!noErrors()) return e;

    Typeset::Selection sel(left, rMarkPrev());

    return parse_tree->addNode<4>(OP_LAMBDA, sel, {capture_list, referenced_upvalues, params, e});
}

ParseNode Parser::fraction() alloc_except {
    Typeset::Selection c = selection();
    advance();

    switch (currentType()) {
        case DOUBLESTRUCK_D: return fractionDeriv(c, OP_DERIVATIVE, DOUBLESTRUCK_D);
        case PARTIAL: return fractionDeriv(c, OP_PARTIAL, PARTIAL);
        default: return fractionDefault(c);
    }
}

ParseNode Parser::fractionDeriv(const Typeset::Selection& c, Op type, TokenType tt) alloc_except {
    const size_t first_index = index;
    size_t second_index;
    ParseNode pn;
    advance();
    if(match(ARGCLOSE)){
        second_index = index;
        CONSUME_CONSTRUCT(tt, c);
        ParseNode id = isolatedIdentifier();
        CONSUME_CONSTRUCT(ARGCLOSE, c);
        ParseNode expr = multiplication();
        if(inErrorState()) return promoteError(c);
        Typeset::Selection sel(c.left, rMarkPrev());
        ParseNode val = parse_tree->addTerminal(OP_IDENTIFIER, Typeset::Selection(parse_tree->getSelection(id)));
        pn = parse_tree->addNode<3>(type, sel, {expr, id, val});
    }else{
        ParseNode expr = multiplication();
        CONSUME_CONSTRUCT(ARGCLOSE, c);
        second_index = index;
        CONSUME_CONSTRUCT(tt, c);
        ParseNode id = isolatedIdentifier();
        CONSUME_CONSTRUCT(ARGCLOSE, c);
        ParseNode val = parse_tree->addTerminal(OP_IDENTIFIER, Typeset::Selection(parse_tree->getSelection(id)));
        pn = parse_tree->addNode<3>(type, c, {expr, id, val});
    }

    tokens[first_index].pn = pn;
    tokens[second_index].pn = pn;
    tokens[first_index-1].pn = pn;

    return pn;
}

ParseNode Parser::fractionDefault(const Typeset::Selection& c) alloc_except {
    const size_t fraction_index = index - 1;
    ParseNode num = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode den = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);

    ParseNode pn = parse_tree->addNode<2>(OP_FRACTION, c, {num, den});
    tokens[fraction_index].pn = pn;

    return pn;
}

ParseNode Parser::binomial() alloc_except {
    Typeset::Selection c = selection();
    const size_t fraction_index = index;
    advance();

    ParseNode n = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode k = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);

    ParseNode pn = parse_tree->addNode<2>(OP_BINOMIAL, c, {n, k});
    tokens[fraction_index].pn = pn;

    return pn;
}

ParseNode Parser::superscript(ParseNode lhs, Typeset::Marker left) alloc_except {
    const Typeset::Marker right = rMark();
    advance();

    ParseNode n;

    switch (currentType()) {
        case TRANSPOSE:{
            advance();
            n = parse_tree->addUnary(OP_TRANSPOSE, Typeset::Selection(left, right), lhs);
            break;
        }
        case DAGGER:{
            advance();
            n = parse_tree->addUnary(OP_DAGGER, Typeset::Selection(left, right), lhs);
            break;
        }
        case PLUS:{
            advance();
            n = parse_tree->addUnary(OP_PSEUDO_INVERSE, Typeset::Selection(left, right), lhs);
            break;
        }
        case CONJUNCTION:
        case CARET:{
            advance();
            n = parse_tree->addUnary(OP_ACCENT_HAT, Typeset::Selection(left, right), lhs);
            break;
        }
        case DISJUNCTION:{
            advance();
            n = parse_tree->addUnary(OP_BIJECTIVE_MAPPING, Typeset::Selection(left, right), lhs);
            break;
        }
        case COMPLEMENT:{
            advance();
            n = parse_tree->addUnary(OP_COMPLEMENT, Typeset::Selection(left, right), lhs);
            break;
        }
        default:
            static constexpr size_t TYPESET_RATHER_THAN_CARET = 1;
            if(parse_tree->getOp(lhs) == OP_POWER && parse_tree->getParserFlag(lhs) == TYPESET_RATHER_THAN_CARET){
                //Due to typesetting the precedence of adjacent scripts x^{a}^{b} would parse incorrectly
                //as (x^{a})^{b}, except that we patch it here
                index--;
                current = tokens[index];
                next = tokens[index+1];
                prev = (index > 0) ? tokens[index-1] : Token();
                ParseNode new_power = superscript(parse_tree->rhs(lhs), parse_tree->getRight(parse_tree->lhs(lhs)));
                parse_tree->setArg<1>(lhs, new_power);
                parse_tree->setRight(lhs, right);
                return lhs;
            }
            ParseNode exponent = expression();
            n = parse_tree->addNode<2>(OP_POWER, Typeset::Selection(left, right), {lhs, exponent});
            parse_tree->setParserFlag(n, TYPESET_RATHER_THAN_CARET);
    }

    CONSUME_CONSTRUCT(ARGCLOSE, Typeset::Selection(left, right));

    return n;
}

ParseNode Parser::subscript(ParseNode lhs, const Typeset::Marker& right) alloc_except {
    Typeset::Marker left = parse_tree->getLeft(lhs);
    Typeset::Selection selection(left, right);
    advance();

    ParseNode first = subExpr<true>();
    if(parse_tree->getOp(first) == OP_EQUAL_TO){
        parse_tree->prepareNary();
        parse_tree->addNaryChild(lhs);
        parse_tree->addNaryChild(first);
        while(match(COMMA)) { parse_tree->addNaryChild(comparison()); }

        CONSUME_CONSTRUCT_NARY(ARGCLOSE, selection);

        return parse_tree->finishNary(OP_EVAL, selection);
    }

    parse_tree->prepareNary();
    parse_tree->addNaryChild(lhs);
    parse_tree->addNaryChild(first);
    while(match(COMMA)) { parse_tree->addNaryChild(subExpr()); }

    CONSUME_CONSTRUCT_NARY(ARGCLOSE, selection);

    return parse_tree->finishNary(OP_SUBSCRIPT_ACCESS, selection);
}

ParseNode Parser::dualscript(ParseNode lhs) alloc_except {
    Typeset::Marker left = parse_tree->getLeft(lhs);
    Typeset::Marker right = rMark();
    Typeset::Selection c(left, right);
    advance();

    switch (currentType()) {
        case TRANSPOSE:{
            advance();
            assert(peek(ARGCLOSE));
            return parse_tree->addUnary(OP_TRANSPOSE, c, subscript(lhs, right));
        }
        case DAGGER:{
            advance();
            assert(peek(ARGCLOSE));
            return parse_tree->addUnary(OP_DAGGER, c, subscript(lhs, right));
        }
        case MULTIPLY:{
            parse_tree->setRight(lhs, right);
            advance();
            assert(peek(ARGCLOSE));
            return subscript(lhs, right);
        }
        case PLUS:{
            advance();
            assert(peek(ARGCLOSE));
            return parse_tree->addUnary(OP_PSEUDO_INVERSE, c, subscript(lhs, right));
        }
        default:
            ParseNode power = expression();
            if(!peek(ARGCLOSE)){ expectError(ARGCLOSE); return promoteError(c); }
            return parse_tree->addNode<2>(OP_POWER, c, {subscript(lhs, right), power});
    }
}

template<bool first_arg>
ParseNode Parser::subExpr() alloc_except {
    ParseNode first;

    if(first_arg && match(BAR)){
        const size_t open_index = index;
        Typeset::Marker left = lMarkPrev();
        ParseNode child = comparison();

        // This could be an evaluation e.g. "(x + y)ˌₓ₌₁", or an absolute value xˌᵢˌ
        if(!match(BAR))
            return parse_tree->getOp(child) == OP_EQUAL_TO ? child : error(EXPECT_RPAREN);

        // Link grouping
        tokens[open_index].flag = index-1;
        tokens[index-1].flag = open_index;

        Typeset::Selection sel(left, rMarkPrev());
        first = parse_tree->addUnary(OP_ABS, sel, child);
    }else{
        first = peek(COLON) ?
              parse_tree->addTerminal(OP_SLICE_ALL, selection()) :
              expression();
    }

    if(!match(COLON))
        return first; //Simple subscript
    else if(peek(COMMA) || peek(ARGCLOSE))
        return parse_tree->addUnary(OP_SLICE, first); //x_:,1 access

    ParseNode second = peek(COLON) ?
                       parse_tree->addTerminal(OP_SLICE_ALL, selection()) :
                       expression();

    if(!match(COLON)) return parse_tree->addNode<2>(OP_SLICE, {first, second});
    else return parse_tree->addNode<3>(OP_SLICE, {first, second, expression()});
}

ParseNode Parser::matrix() alloc_except {
    const size_t matrix_index = index;
    const Typeset::Selection c = selection();
    size_t argc = c.getConstructArgSize();
    advance();

    parse_tree->prepareNary();
    for(size_t i = 0; i < argc; i++){
        parse_tree->addNaryChild(expression());
        CONSUME_CONSTRUCT_NARY(ARGCLOSE, c);
    }

    const size_t nrows = c.getMatrixRows();
    assert(argc % nrows == 0);
    const size_t ncols = argc / nrows;
    ParseNode m = parse_tree->finishMatrix(nrows, ncols, c);
    tokens[matrix_index].pn = m;
    if(argc == 1) return error(SCALAR_MATRIX, c);

    return m;
}

ParseNode Parser::cases() alloc_except {
    const size_t cases_index = index;
    const Typeset::Selection c = selection();
    advance();
    size_t argc = c.getConstructArgSize();

    parse_tree->prepareNary();
    for(size_t i = 0; i < argc; i++){
        parse_tree->addNaryChild(disjunction());
        CONSUME_CONSTRUCT_NARY(ARGCLOSE, c);
    }

    ParseNode pn = parse_tree->finishNary(OP_CASES, c);
    tokens[cases_index].pn = pn;

    return pn;
}

ParseNode Parser::squareRoot() alloc_except {
    const size_t sqrt_index = index;
    const Typeset::Selection c = selection();
    advance();
    ParseNode n = parse_tree->addUnary(OP_SQRT, c, expression());
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    tokens[sqrt_index].pn = n;

    return n;
}

ParseNode Parser::nRoot() alloc_except {
    const size_t nrt_index = index;
    const Typeset::Selection c = selection();
    advance();
    ParseNode base = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode arg = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode pn = parse_tree->addNode<2>(OP_ROOT, c, {arg, base});
    tokens[nrt_index].pn = pn;

    return pn;
}

ParseNode Parser::limit() alloc_except {
    const size_t limit_index = index;
    const Typeset::Selection c = selection();
    const Typeset::Marker left = c.left;
    advance();
    ParseNode id = isolatedIdentifier();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode lim = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode expr = expression();
    if(inErrorState()) return promoteError(c);
    const Typeset::Selection sel(left, rMarkPrev());
    ParseNode pn = parse_tree->addNode<3>(OP_LIMIT, sel, {id, lim, expr});
    tokens[limit_index].pn = pn;

    return pn;
}

ParseNode Parser::indefiniteIntegral() alloc_except {
    const size_t integral_index = index;
    const Typeset::Marker left = lMark();
    advance();
    ParseNode kernel = expression();
    const size_t closing_d_index = index;
    CONSUME(DOUBLESTRUCK_D);

    // Link groupings
    tokens[closing_d_index].flag = integral_index;
    tokens[integral_index].flag = closing_d_index;

    ParseNode var = isolatedIdentifier();
    const Typeset::Selection sel(left, rMarkPrev());

    ParseNode pn = parse_tree->addNode<2>(OP_INTEGRAL, sel, {var, kernel});
    tokens[integral_index].pn = tokens[closing_d_index].pn = pn;

    return pn;
}

ParseNode Parser::definiteIntegral() alloc_except {
    const size_t integral_index = index;
    const Typeset::Selection c = selection();
    const Typeset::Marker left = c.left;
    advance();
    ParseNode tf = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode t0 = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    ParseNode kernel = expression();
    const size_t closing_d_index = index;
    CONSUME_CONSTRUCT(DOUBLESTRUCK_D, c);

    // Link groupings
    tokens[closing_d_index].flag = integral_index;
    tokens[integral_index].flag = closing_d_index;

    ParseNode var = isolatedIdentifier();
    if(inErrorState()) return promoteError(c);
    const Typeset::Selection sel(left, rMarkPrev());

    ParseNode pn = parse_tree->addNode<4>(OP_DEFINITE_INTEGRAL, sel, {var, tf, t0, kernel});
    tokens[integral_index].pn = tokens[closing_d_index].pn = pn;

    return pn;
}

ParseNode Parser::oneDim(Op type) alloc_except {
    Typeset::Selection c(lMarkPrev(), rMark());
    advance();
    parsing_dims = true;
    ParseNode child = expression();
    parsing_dims = false;
    CONSUME_CONSTRUCT(ARGCLOSE, c);
    return parse_tree->addUnary(type, c, child);
}

ParseNode Parser::twoDims(Op type) alloc_except {
    Typeset::Selection c(lMarkPrev(), rMark());
    advance();
    parsing_dims = true;
    ParseNode lhs = expression();
    if(!match(TIMES)){
        parsing_dims = false;
        error(ErrorCode::INVALID_ARGS, Typeset::Selection(rMarkPrev(), rMarkPrev()));
        return promoteError(c);
    }
    ParseNode rhs = expression();
    parsing_dims = false;
    if(!match(ARGCLOSE)){
        error(ErrorCode::INVALID_ARGS, Typeset::Selection(rMarkPrev(), rMarkPrev()));
        return promoteError(c);
    }

    return parse_tree->addNode<2>(type, c, {lhs, rhs});
}

ParseNode Parser::trig(Op type) alloc_except {
    const size_t token_index = index;
    const Typeset::Marker left = lMark();
    advance();
    switch (currentType()) {
        case TOKEN_SUPERSCRIPT:{
            advance();
            ParseNode power = expression();
            CONSUME(ARGCLOSE);

            ParseNode fn = parse_tree->addLeftUnary(type, left, arg());
            const Typeset::Marker right = parse_tree->getRight(fn);
            Typeset::Selection c(left, right);
            if(parse_tree->getOp(power) == OP_UNARY_MINUS)
                return error(AMBIGIOUS_TRIG_POWER, c);
            ParseNode pn = parse_tree->addNode<2>(OP_POWER, c, {fn, power});
            tokens[token_index].pn = pn;
            return pn;
        }

        default: {
            ParseNode pn = parse_tree->addLeftUnary(type, left, arg());
            tokens[token_index].pn = pn;
            return pn;
        }
    }
}

ParseNode Parser::log() alloc_except {
    const size_t token_index = index;
    const Typeset::Marker left = lMark();
    advance();
    switch(currentType()){
        case TOKEN_SUBSCRIPT:{
            advance();
            ParseNode base = expression();
            CONSUME(ARGCLOSE);
            ParseNode child_arg = arg();
            const Typeset::Marker right = parse_tree->getRight(child_arg);
            Typeset::Selection c(left, right);
            ParseNode pn = parse_tree->addNode<2>(OP_LOGARITHM_BASE, c, {child_arg, base});
            tokens[token_index].pn = pn;
            return pn;
        }

        default: {
            ParseNode pn = parse_tree->addLeftUnary(OP_LOGARITHM, left, arg());
            tokens[token_index].pn = pn;
            return pn;
        }
    }
}

ParseNode Parser::oneArgRequireParen(Op type) alloc_except {
    const Typeset::Marker start = lMark();
    advance();
    const size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode child = expression();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    return parse_tree->addUnary(type, Typeset::Selection(start, rMarkPrev()), child);
}

ParseNode Parser::oneArg(Op type) alloc_except {
    const size_t token_index = index;
    const Typeset::Marker left = lMark();
    advance();
    ParseNode pn = parse_tree->addLeftUnary(type, left, arg());
    tokens[token_index].pn = pn;

    return pn;
}

ParseNode Parser::twoArgs(Op type) alloc_except {
    const Typeset::Marker left = lMark();
    const size_t token_index = index;
    advance();
    const size_t open_index = index;
    CONSUME(LEFTPAREN);
    ParseNode a = expression();
    CONSUME(COMMA);
    ParseNode b = expression();
    const Typeset::Marker right = rMark();
    CONSUME(RIGHTPAREN);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    Typeset::Selection c(left, right);
    ParseNode pn = parse_tree->addNode<2>(type, c, {a, b});

    tokens[token_index].pn = tokens[open_index].pn = tokens[index-1].pn = pn;

    return pn;
}

ParseNode Parser::arg() alloc_except {
    if(peek(LEFTPAREN)) return grouping(OP_GROUP_PAREN, RIGHTPAREN);
    else return leftUnary();
}

ParseNode Parser::big(Op type) alloc_except {
    const size_t big_index = index;
    const Typeset::Marker left = lMark();
    Typeset::Selection err_sel = selection();
    advance();
    ParseNode end = expression();
    CONSUME_CONSTRUCT(ARGCLOSE, err_sel);
    if(!noErrors() || !peek(IDENTIFIER)) return error(EXPECTED_IDENTIFIER, err_sel);
    ParseNode id = terminalAndAdvance(OP_IDENTIFIER);
    if(!match(EQUALS) && !match(LEFTARROW)) return error(EXPECTED_ASSIGNMENT, err_sel);
    ParseNode start = expression();
    ParseNode assign = parse_tree->addNode<2>(OP_ASSIGN, {id, start});
    CONSUME_CONSTRUCT(ARGCLOSE, err_sel);
    ParseNode body = expression();
    if(inErrorState()) return promoteError(err_sel);
    const Typeset::Marker right = rMarkPrev();
    Typeset::Selection sel(left, right);
    ParseNode pn = parse_tree->addNode<3>(type, sel, {assign, end, body});
    tokens[big_index].pn = pn;

    return pn;
}

ParseNode Parser::oneArgConstruct(Op type) alloc_except {
    Typeset::Selection sel = selection();
    advance();
    ParseNode child = disjunction();
    CONSUME_CONSTRUCT(ARGCLOSE, sel);
    return parse_tree->addUnary(type, sel, child);
}

ParseNode Parser::type() {
    return symbolicType();
}

ParseNode Parser::symbolicType() {
    if(!match(SYM)) return complexType();
    if(!peek(LESS)) return parse_tree->addTerminal(OP_SYM, selectionPrev());

    const size_t open_index = index;
    assertMatch(LESS);

    ParseNode child = complexType();
    CONSUME(GREATER);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    ParseNode pn = parse_tree->addUnary(OP_SYM, child);

    return pn;
}

ParseNode Parser::complexType() {
    if(!match(DOUBLESTRUCK_C)) return primaryType();
    if(!peek(LESS)) return generalSet<false>(OP_COMPLEX_NUMS);

    const size_t open_index = index;
    assertMatch(LESS);

    ParseNode child = primaryScalarType();
    CONSUME(GREATER);

    // Link grouping
    tokens[open_index].flag = index-1;
    tokens[index-1].flag = open_index;

    ParseNode pn = parse_tree->addUnary(OP_COMPLEX_WRAPPER, child);

    return pn;
}

ParseNode Parser::primaryType() {
    switch (currentType()) {
        case IDENTIFIER: return identifier();
        case DOUBLESTRUCK_R: return setWithSigns<OP_REALS, OP_POSITIVE_REALS, OP_NEGATIVE_REALS>();
        case DOUBLESTRUCK_Q: return setWithSigns<OP_RATIONALS, OP_POSITIVE_RATIONALS, OP_NEGATIVE_RATIONALS>();
        case DOUBLESTRUCK_Z: return generalSet(OP_INTEGERS);
        case DOUBLESTRUCK_N: return generalSet(OP_NATURALS);
        case DOUBLESTRUCK_B: return generalSet(OP_BOOLEANS);
        case DOUBLESTRUCK_P: return generalSet(OP_PRIMES);
        case DOUBLESTRUCK_H: advance(); return parse_tree->addTerminal(OP_QUATERNIONS, selectionPrev());
        case DOUBLESTRUCK_F: advance(); return parse_tree->addTerminal(OP_FLOATS, selectionPrev());
        case SPECIALORTHOGONAL: return oneArgRequireParen(OP_SPECIAL_ORTHOGONAL);

        case ARGCLOSE: return error(EXPECTED_PRIMARY, Typeset::Selection(rMarkPrev(), rMarkPrev()));

    default:
        return error(EXPECTED_PRIMARY);
    }
}

ParseNode Parser::primaryScalarType() {
    switch (currentType()) {
        case IDENTIFIER: return identifier();
        case DOUBLESTRUCK_R: return setWithSigns<OP_REALS, OP_POSITIVE_REALS, OP_NEGATIVE_REALS>();
        case DOUBLESTRUCK_Q: return setWithSigns<OP_RATIONALS, OP_POSITIVE_RATIONALS, OP_NEGATIVE_RATIONALS>();
        case DOUBLESTRUCK_Z: return generalSet(OP_INTEGERS);
        case DOUBLESTRUCK_N: return generalSet(OP_NATURALS);
        case DOUBLESTRUCK_P: return generalSet(OP_PRIMES);
        case ARGCLOSE: return error(EXPECTED_PRIMARY, Typeset::Selection(rMarkPrev(), rMarkPrev()));

    default:
        return error(EXPECTED_PRIMARY);
    }
}

}
