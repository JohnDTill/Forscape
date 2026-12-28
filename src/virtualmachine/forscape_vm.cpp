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
        case Code::OP_EQUAL: execute(ast.rhs(pn)); break;
        case Code::OP_GROUP_PAREN:
        case Code::OP_GROUP_BRACKET: execute(ast.child(pn)); break;
        case Code::OP_IDENTIFIER: readStack(pn); break;
        case Code::OP_PRINT: print(pn); break;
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
    const size_t offset = ast.getNumArgs(pn);
    assert(offset != NONE);
    assert(offset <= stack.size());

    std::cout << "Read stack slot " << stack.size()-offset << std::endl;

    stack.push_back(stack[stack.size()-offset]);
}

ValueIndex VirtualMachine::pop() noexcept {
    ValueIndex value = stack.back();
    stack.pop_back();
    return value;
}

}
