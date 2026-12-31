#ifndef FORSCAPE_VM_H
#define FORSCAPE_VM_H

#include "forscape_message.h"
#include "forscape_program_data.h"
#include "readerwriterqueue/readerwriterqueue.h"
#undef TRUE
#undef FALSE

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
    std::vector<ValueIndex> cells;
    ControlFlow flow = ControlFlow::Normal;
    size_t frame_base = 0;
    size_t call_depth = 0;
    ValueIndex active_closure = ValueSystem::UNKNOWN;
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
    void matrixLiteral(ParseNode pn);
    void sizedMatrix(ParseNode pn);
    void identityAutosize(ParseNode pn);
    void transpose(ParseNode pn);
    void hat(ParseNode pn);
    void vee(ParseNode pn);
    void unitVector(ParseNode pn);
    void pseudoInverse(ParseNode pn);
    void dotProduct(ParseNode pn);
    void crossProduct(ParseNode pn);
    void matrixDimQuery(ParseNode pn);
    void definiteIntegral(ParseNode pn);
    void derivative(ParseNode pn);
    void normExpr(ParseNode pn);
    void subscriptAccess(ParseNode pn);
    void elementwiseAssignment(ParseNode pn);
    void rangedForStmt(ParseNode pn);
    void evalSubscriptIndices(ParseNode sub, size_t dim, std::vector<size_t>& out, bool& is_slice);
    void resolveSubscriptAccess(
        ParseNode pn, ValueIndex target,
        std::vector<size_t>& row_indices, std::vector<size_t>& col_indices, bool& scalar_result);
    template<bool IsApprox> void approxComparison(ParseNode pn);
    void logicalNot(ParseNode pn);
    void logicalAnd(ParseNode pn);
    void logicalOr(ParseNode pn);
    template<bool IsEqual> void equality(ParseNode pn);
    template<bool IsGreater> void ordering(ParseNode pn);
    void assertStmt(ParseNode pn);
    void unaryMath(ParseNode pn);
    void binaryMath(ParseNode pn);
    template<bool IsSum> void bigOp(ParseNode pn);
    void casesExpr(ParseNode pn);
    void block(ParseNode pn);
    void lexicalScope(ParseNode pn);
    void reassign(ParseNode pn);
    void ifStmt(ParseNode pn);
    void whileStmt(ParseNode pn);
    void forStmt(ParseNode pn);
    void switchStmt(ParseNode pn);
    void algDecl(ParseNode pn);
    void lambdaExpr(ParseNode pn);
    ValueIndex makeClosure(ParseNode pn);
    void equalDecl(ParseNode pn);
    void letDecl(ParseNode pn);
    void call(ParseNode pn);
    void returnStmt(ParseNode pn);
    void print(ParseNode pn);
    void readStack(ParseNode pn);

    size_t allocCell(ValueIndex val);
    ValueIndex readSlot(ParseNode id) const noexcept;
    void writeSlot(ParseNode id, ValueIndex val) noexcept;
    size_t readCellId(ParseNode id) const noexcept;
    void pushBinding(ParseNode lhs, ValueIndex val);
    ValueIndex pop() noexcept;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_VM_H
