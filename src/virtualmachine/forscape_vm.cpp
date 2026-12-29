#include "forscape_vm.h"
#include "forscape_parse_tree.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <span>

namespace Forscape {

VirtualMachine::VirtualMachine(Code::ParseTree& ast, TypeSystem& ts, ValueSystem& vs, ProgramData& data) noexcept
    : ast(ast), ts(ts), vs(vs), data(data) {}

void VirtualMachine::run() {
    execute(ast.root);
    std::cout << "VM ran" << std::endl;
}

void VirtualMachine::runProgram(std::shared_ptr<ProgramData> program_data) {
    try {
        VirtualMachine vm(program_data->ast, program_data->ts, program_data->vs, *program_data);
        vm.run();

        program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
    }catch(const RuntimeError&){
        // Error reporting to the main thread is handled before throwing RuntimeError.
    }
}

void VirtualMachine::execute(ParseNode pn) {
    assert(pn != nullptr);

    switch(ast.getOp(pn)){
        case Code::OP_ABS:
        case Code::OP_ARCCOSECANT:
        case Code::OP_ARCCOSINE:
        case Code::OP_ARCCOTANGENT:
        case Code::OP_ARCSECANT:
        case Code::OP_ARCSINE:
        case Code::OP_ARCTANGENT:
        case Code::OP_CEIL:
        case Code::OP_COSECANT:
        case Code::OP_COSINE:
        case Code::OP_COTANGENT:
        case Code::OP_EXP:
        case Code::OP_FACTORIAL:
        case Code::OP_FLOOR:
        case Code::OP_HYPERBOLIC_ARCCOSECANT:
        case Code::OP_HYPERBOLIC_ARCCOSINE:
        case Code::OP_HYPERBOLIC_ARCCOTANGENT:
        case Code::OP_HYPERBOLIC_ARCSECANT:
        case Code::OP_HYPERBOLIC_ARCSINE:
        case Code::OP_HYPERBOLIC_ARCTANGENT:
        case Code::OP_HYPERBOLIC_COSECANT:
        case Code::OP_HYPERBOLIC_COSINE:
        case Code::OP_HYPERBOLIC_COTANGENT:
        case Code::OP_HYPERBOLIC_SECANT:
        case Code::OP_HYPERBOLIC_SINE:
        case Code::OP_HYPERBOLIC_TANGENT:
        case Code::OP_LOGARITHM:
        case Code::OP_NATURAL_LOG:
        case Code::OP_SECANT:
        case Code::OP_SIGN_FUNCTION:
        case Code::OP_SINE:
        case Code::OP_SQRT:
        case Code::OP_TANGENT: unaryMath(pn); break;
        case Code::OP_ADDITION: addition(pn); break;
        case Code::OP_ASSERT: assertStmt(pn); break;
        case Code::OP_BINOMIAL:
        case Code::OP_LOGARITHM_BASE:
        case Code::OP_MODULUS:
        case Code::OP_ROOT: binaryMath(pn); break;
        case Code::OP_BLOCK: for(size_t i = 0; i < ast.getNumArgs(pn); i++) execute(ast.arg(pn, i)); break;
        case Code::OP_DIVIDE:
        case Code::OP_FORWARDSLASH:
        case Code::OP_FRACTION: division(pn); break;
        case Code::OP_EQUAL: execute(ast.rhs(pn)); break;
        case Code::OP_EQUAL_TO: equality<true>(pn); break;
        case Code::OP_GREATER: ordering<true>(pn); break;
        case Code::OP_GROUP_PAREN:
        case Code::OP_GROUP_BRACKET: execute(ast.child(pn)); break;
        case Code::OP_IDENTIFIER: readStack(pn); break;
        case Code::OP_IMPLICIT_MULTIPLY:
        case Code::OP_MULTIPLICATION: multiplication(pn); break;
        case Code::OP_LESS: ordering<false>(pn); break;
        case Code::OP_LET: if(ast.arg<2>(pn) != nullptr) execute(ast.arg<2>(pn)); break;
        case Code::OP_LEXICAL_SCOPE: lexicalScope(pn); break;
        case Code::OP_LOGICAL_AND: logicalAnd(pn); break;
        case Code::OP_LOGICAL_NOT: logicalNot(pn); break;
        case Code::OP_LOGICAL_OR: logicalOr(pn); break;
        case Code::OP_NOT_EQUAL: equality<false>(pn); break;
        case Code::OP_PRINT: print(pn); break;
        case Code::OP_SUBTRACTION: subtraction(pn); break;
        case Code::OP_UNARY_MINUS: negate(pn); break;
        case Code::OP_VALUE: stack.push_back(ast.getValueIndex(pn));
            {
                std::string str;
                vs.writeValue(ast.getValueIndex(pn), str);
                std::cout << "Push " << str << " on slot " << stack.size()-1 << " from " << ast.getSelection(pn).str() << std::endl;
            }
            break;

        case Code::OP_SETTINGS_UPDATE:
        case Code::OP_SYM: break;  // EVENTUALLY: assert(false);

        default: error(ast.getSelection(pn), "Interpretation not implemented for " + std::to_string(ast.getOp(pn)));
    }
}

void VirtualMachine::error(const Typeset::Selection& sel, std::string str) {
    Error err(sel, str);
    data.terminateWithRuntimeError(err);
}

void VirtualMachine::addition(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ADDITION);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);

    const size_t base = stack.size();
    for(size_t i = 0; i < nargs; i++) execute(ast.arg(pn, i));

    std::span<const ValueIndex> vals(stack.data() + base, nargs);
    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    ValueIndex result = ValueSystem::UNKNOWN;

    if(kind == TKI_Scalar){
        result = vs.addScalars(vals, ast.getRationalConversionOption(pn));
    }else if(kind == TKI_String){
        result = vs.concatStrings(vals);
    }else if(kind == TKI_Unknown){
        const ValueType vt = vs.getType(vals[0]);
        if(vt == VT_CasNode){
            result = vs.addScalars(vals, ast.getRationalConversionOption(pn));
        }else if(vt == VT_String){
            result = vs.concatStrings(vals);
        }else{
            error(ast.getSelection(pn), "Runtime '+' not implemented for this type");
        }
    }else{
        error(ast.getSelection(pn), "Runtime '+' not implemented for this type");
    }

    stack.resize(base);
    stack.push_back(result);
}

void VirtualMachine::subtraction(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SUBTRACTION);
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(lhs) == VT_CasNode && vs.getType(rhs) == VT_CasNode)){
        stack.push_back(vs.subScalar(lhs, rhs, ast.getRationalConversionOption(pn)));
    }else{
        error(ast.getSelection(pn), "Runtime '-' not implemented for this type");
    }
}

void VirtualMachine::negate(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNARY_MINUS);
    execute(ast.child(pn));
    const ValueIndex val = pop();

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(val) == VT_CasNode)){
        stack.push_back(vs.negScalar(val, ast.getRationalConversionOption(pn)));
    }else{
        error(ast.getSelection(pn), "Runtime unary '-' not implemented for this type");
    }
}

void VirtualMachine::multiplication(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_MULTIPLICATION || ast.getOp(pn) == Code::OP_IMPLICIT_MULTIPLY);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);

    const size_t base = stack.size();
    for(size_t i = 0; i < nargs; i++) execute(ast.arg(pn, i));

    std::span<const ValueIndex> vals(stack.data() + base, nargs);
    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    ValueIndex result = ValueSystem::UNKNOWN;

    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(vals[0]) == VT_CasNode)){
        result = vs.mulScalars(vals, ast.getRationalConversionOption(pn));
    }else{
        error(ast.getSelection(pn), "Runtime '*' not implemented for this type");
    }

    stack.resize(base);
    stack.push_back(result);
}

void VirtualMachine::division(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DIVIDE ||
           ast.getOp(pn) == Code::OP_FORWARDSLASH ||
           ast.getOp(pn) == Code::OP_FRACTION);
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(lhs) == VT_CasNode && vs.getType(rhs) == VT_CasNode)){
        if(vs.isNumericZero(rhs)) error(ast.getSelection(pn), "Division by zero");
        stack.push_back(vs.divScalar(lhs, rhs, ast.getRationalConversionOption(pn)));
    }else{
        error(ast.getSelection(pn), "Runtime '/' not implemented for this type");
    }
}

void VirtualMachine::logicalNot(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LOGICAL_NOT);
    execute(ast.child(pn));
    const ValueIndex val = pop();

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Bool || kind == TKI_SymBool || (kind == TKI_Unknown && vs.getType(val) == VT_CasNode)){
        stack.push_back(vs.logicalNot(val));
    }else{
        error(ast.getSelection(pn), "Runtime '¬' not implemented for this type");
    }
}

void VirtualMachine::logicalAnd(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LOGICAL_AND);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind != TKI_Bool && kind != TKI_SymBool && kind != TKI_Unknown){
        error(ast.getSelection(pn), "Runtime '∧' not implemented for this type");
    }

    ValueIndex acc = ValueSystem::TRUE;
    for(size_t i = 0; i < nargs; i++){
        execute(ast.arg(pn, i));
        const ValueIndex v = pop();
        if(vs.getType(v) != VT_CasNode)
            error(ast.getSelection(pn), "Runtime '∧' requires Boolean operands");
        if(vs.isFalse(v)){
            stack.push_back(ValueSystem::FALSE);
            return;
        }
        if(!vs.isTrue(v))
            acc = vs.isTrue(acc) ? v : vs.logicalAnd(acc, v);
    }
    stack.push_back(acc);
}

void VirtualMachine::logicalOr(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LOGICAL_OR);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind != TKI_Bool && kind != TKI_SymBool && kind != TKI_Unknown){
        error(ast.getSelection(pn), "Runtime '∨' not implemented for this type");
    }

    ValueIndex acc = ValueSystem::FALSE;
    for(size_t i = 0; i < nargs; i++){
        execute(ast.arg(pn, i));
        const ValueIndex v = pop();
        if(vs.getType(v) != VT_CasNode)
            error(ast.getSelection(pn), "Runtime '∨' requires Boolean operands");
        if(vs.isTrue(v)){
            stack.push_back(ValueSystem::TRUE);
            return;
        }
        if(!vs.isFalse(v))
            acc = vs.isFalse(acc) ? v : vs.logicalOr(acc, v);
    }
    stack.push_back(acc);
}

void VirtualMachine::unaryMath(ParseNode pn) {
    execute(ast.child(pn));
    const ValueIndex val = pop();

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(val) == VT_CasNode)){
        if(ast.getOp(pn) == Code::OP_FACTORIAL && vs.isNegativeNumeric(val))
            error(ast.getSelection(pn), "Factorial requires non-negative operand");
        const ValueIndex res = vs.unaryScalarMath(ast.getOp(pn), val, ast.getRationalConversionOption(pn));
        if(vs.isNan(res)) error(ast.getSelection(pn), "Math domain error");
        stack.push_back(res);
    }else{
        error(ast.getSelection(pn), "Runtime math function not implemented for this type");
    }
}

void VirtualMachine::binaryMath(ParseNode pn) {
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();

    const Code::Op op = ast.getOp(pn);
    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && vs.getType(lhs) == VT_CasNode && vs.getType(rhs) == VT_CasNode)){
        if((op == Code::OP_MODULUS || op == Code::OP_ROOT) && vs.isNumericZero(rhs))
            error(ast.getSelection(pn), "Division by zero");
        if(op == Code::OP_BINOMIAL){
            if(const char* dom_err = vs.checkBinomialDomain(lhs, rhs))
                error(ast.getSelection(pn), dom_err);
        }
        const ValueIndex res = vs.binaryScalarMath(op, lhs, rhs, ast.getRationalConversionOption(pn));
        if(vs.isNan(res)) error(ast.getSelection(pn), "Math domain error");
        stack.push_back(res);
    }else{
        error(ast.getSelection(pn), "Runtime math function not implemented for this type");
    }
}

void VirtualMachine::lexicalScope(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LEXICAL_SCOPE);
    const size_t base = stack.size();
    for(size_t i = 0; i < ast.getNumArgs(pn); i++) execute(ast.arg(pn, i));
    stack.resize(base);
}

template<bool IsEqual>
void VirtualMachine::equality(ParseNode pn) {
    assert(ast.getOp(pn) == (IsEqual ? Code::OP_EQUAL_TO : Code::OP_NOT_EQUAL));
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();

    const ValueIndex res = vs.compareEquality(lhs, rhs, IsEqual);
    if(res == ValueSystem::UNKNOWN){
        error(ast.getSelection(pn), IsEqual ? "Runtime '=' not implemented for these types"
                                            : "Runtime '≠' not implemented for these types");
    }
    stack.push_back(res);
}

template<bool IsGreater>
void VirtualMachine::ordering(ParseNode pn) {
    assert(ast.getOp(pn) == (IsGreater ? Code::OP_GREATER : Code::OP_LESS));
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);
    const size_t flag = ast.getParserFlag(pn);

    execute(ast.arg(pn, 0));
    ValueIndex prev = pop();
    for(size_t i = 0; i < nargs - 1; i++){
        execute(ast.arg(pn, i + 1));
        const ValueIndex next = pop();
        const bool allow_equal = ((flag >> i) & 1) != 0;
        const ValueIndex res = vs.compareOrder(prev, next, IsGreater, allow_equal);
        if(res == ValueSystem::UNKNOWN)
            error(ast.getSelection(pn), "Runtime ordering comparison not implemented for these types");
        if(res == ValueSystem::FALSE){
            stack.push_back(ValueSystem::FALSE);
            return;
        }
        prev = next;
    }
    stack.push_back(ValueSystem::TRUE);
}

void VirtualMachine::assertStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ASSERT);
    execute(ast.child(pn));
    const ValueIndex cond = pop();
    if(vs.isFalse(cond)) error(ast.getSelection(pn), "Assertion failed");
    else if(!vs.isTrue(cond)) error(ast.getSelection(pn), "Assertion condition did not evaluate to Boolean");
}

void VirtualMachine::print(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_PRINT);

    const size_t nargs = ast.getNumArgs(pn);
    std::string* str = new std::string();

    for(size_t i = 0; i < nargs; i++){
        std::cout << "PRINTING " << ast.str(ast.arg(pn, i)) << std::endl;
        execute(ast.arg(pn, i));

        ValueIndex value = pop();
        vs.writeValue(value, *str, ContextPrint);
    }

    Message msg;
    msg.type = MT_Print;
    msg.payload.str = str;
    data.msg_queue.enqueue(msg);

    std::cout << "Printing " << *str << std::endl;
}

void VirtualMachine::readStack(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTIFIER);
    const size_t slot = ast.getNumArgs(pn);
    assert(slot < stack.size());

    std::cout << "Read stack slot " << slot << std::endl;

    stack.push_back(stack[slot]);
}

ValueIndex VirtualMachine::pop() noexcept {
    ValueIndex value = stack.back();
    stack.pop_back();
    return value;
}

}
