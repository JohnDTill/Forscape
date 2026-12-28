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
        case Code::OP_ADDITION: addition(pn); break;
        case Code::OP_BLOCK: for(size_t i = 0; i < ast.getNumArgs(pn); i++) execute(ast.arg(pn, i)); break;
        case Code::OP_DIVIDE:
        case Code::OP_FORWARDSLASH:
        case Code::OP_FRACTION: division(pn); break;
        case Code::OP_EQUAL: execute(ast.rhs(pn)); break;
        case Code::OP_GROUP_PAREN:
        case Code::OP_GROUP_BRACKET: execute(ast.child(pn)); break;
        case Code::OP_IDENTIFIER: readStack(pn); break;
        case Code::OP_IMPLICIT_MULTIPLY:
        case Code::OP_MULTIPLICATION: multiplication(pn); break;
        case Code::OP_LET: if(ast.arg<2>(pn) != nullptr) execute(ast.arg<2>(pn)); break;
        case Code::OP_LOGICAL_AND: logicalAnd(pn); break;
        case Code::OP_LOGICAL_NOT: logicalNot(pn); break;
        case Code::OP_LOGICAL_OR: logicalOr(pn); break;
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
