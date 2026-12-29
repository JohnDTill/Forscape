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

    enum class ControlFlow : uint8_t {
        Normal,
        Break,
        Continue,
        Return,
    };

    std::vector<ValueIndex> stack;
    ControlFlow flow = ControlFlow::Normal;
    size_t frame_base = 0;
    size_t call_depth = 0;
    ValueIndex return_value = ValueSystem::UNKNOWN;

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
    template<bool IsSum> void bigOp(ParseNode pn);
    void block(ParseNode pn);
    void lexicalScope(ParseNode pn);
    void reassign(ParseNode pn);
    void ifStmt(ParseNode pn);
    void whileStmt(ParseNode pn);
    void forStmt(ParseNode pn);
    void switchStmt(ParseNode pn);
    void call(ParseNode pn);
    void returnStmt(ParseNode pn);
    void print(ParseNode pn);
    void readStack(ParseNode pn);

    size_t resolveSlot(ParseNode id) const noexcept;
    ValueIndex pop() noexcept;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_VM_H
