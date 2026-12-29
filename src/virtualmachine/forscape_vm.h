#ifndef FORSCAPE_VM_H
#define FORSCAPE_VM_H

#include "forscape_message.h"
#include "forscape_program_data.h"
#include "readerwriterqueue/readerwriterqueue.h"

namespace Forscape {

namespace Code { class ParseTree; }
class TypeSystem;
class ValueSystem;

class VirtualMachine {
private:
    Code::ParseTree& ast;
    TypeSystem& ts;
    ValueSystem& vs;
    ProgramData& data;

    std::vector<ValueIndex> stack;

public:
    VirtualMachine(Code::ParseTree& ast, TypeSystem& ts, ValueSystem& vs, ProgramData& data) noexcept;
    void run();
    static void runProgram(std::shared_ptr<ProgramData> program_data);

private:
    void execute(ParseNode pn);
    void error(const Selection& sel, std::string str);
    void addition(ParseNode pn);
    void subtraction(ParseNode pn);
    void negate(ParseNode pn);
    void multiplication(ParseNode pn);
    void division(ParseNode pn);
    void logicalNot(ParseNode pn);
    void logicalAnd(ParseNode pn);
    void logicalOr(ParseNode pn);
    template<bool IsEqual> void equality(ParseNode pn);
    template<bool IsGreater> void ordering(ParseNode pn);
    void assertStmt(ParseNode pn);
    void unaryMath(ParseNode pn);
    void binaryMath(ParseNode pn);
    void lexicalScope(ParseNode pn);
    void print(ParseNode pn);
    void readStack(ParseNode pn);

    ValueIndex pop() noexcept;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_VM_H
