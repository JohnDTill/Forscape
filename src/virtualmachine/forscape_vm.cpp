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
        case Code::OP_ABS: unaryMath(pn); break;
        case Code::OP_ADDITION: addition(pn); break;
        case Code::OP_ALGORITHM: break;
        case Code::OP_ARCCOSECANT: unaryMath(pn); break;
        case Code::OP_ARCCOSINE: unaryMath(pn); break;
        case Code::OP_ARCCOTANGENT: unaryMath(pn); break;
        case Code::OP_ARCSECANT: unaryMath(pn); break;
        case Code::OP_ARCSINE: unaryMath(pn); break;
        case Code::OP_ARCTANGENT: unaryMath(pn); break;
        case Code::OP_ASSERT: assertStmt(pn); break;
        case Code::OP_BINOMIAL: binaryMath(pn); break;
        case Code::OP_BLOCK: block(pn); break;
        case Code::OP_BREAK: flow = ControlFlow::Break; break;
        case Code::OP_CALL: call(pn); break;
        case Code::OP_CEIL: unaryMath(pn); break;
        case Code::OP_COMP_ERR_FUNC: unaryMath(pn); break;
        case Code::OP_CONTINUE: flow = ControlFlow::Continue; break;
        case Code::OP_COSECANT: unaryMath(pn); break;
        case Code::OP_COSINE: unaryMath(pn); break;
        case Code::OP_COTANGENT: unaryMath(pn); break;
        case Code::OP_CROSS: multiplication(pn); break;
        case Code::OP_DIVIDE: division(pn); break;
        case Code::OP_EQUAL: execute(ast.rhs(pn)); break;
        case Code::OP_EQUAL_TO: equality<true>(pn); break;
        case Code::OP_ERROR_FUNCTION: unaryMath(pn); break;
        case Code::OP_EXP: unaryMath(pn); break;
        case Code::OP_EXPR_STMT: execute(ast.child(pn)); pop(); break;
        case Code::OP_FACTORIAL: unaryMath(pn); break;
        case Code::OP_FLOOR: unaryMath(pn); break;
        case Code::OP_FOR: forStmt(pn); break;
        case Code::OP_FORWARDSLASH: division(pn); break;
        case Code::OP_FRACTION: division(pn); break;
        case Code::OP_GREATER: ordering<true>(pn); break;
        case Code::OP_GROUP_BRACKET: execute(ast.child(pn)); break;
        case Code::OP_GROUP_PAREN: execute(ast.child(pn)); break;
        case Code::OP_HYPERBOLIC_ARCCOSECANT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCCOSINE: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCSECANT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCSINE: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_ARCTANGENT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COSECANT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COSINE: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_COTANGENT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_SECANT: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_SINE: unaryMath(pn); break;
        case Code::OP_HYPERBOLIC_TANGENT: unaryMath(pn); break;
        case Code::OP_IDENTIFIER: readStack(pn); break;
        case Code::OP_IF: ifStmt(pn); break;
        case Code::OP_IF_ELSE: ifStmt(pn); break;
        case Code::OP_IMPLICIT_MULTIPLY: multiplication(pn); break;
        case Code::OP_LESS: ordering<false>(pn); break;
        case Code::OP_LET: if(ast.arg<2>(pn) != nullptr) execute(ast.arg<2>(pn)); break;
        case Code::OP_LEXICAL_SCOPE: lexicalScope(pn); break;
        case Code::OP_LOGARITHM: unaryMath(pn); break;
        case Code::OP_LOGARITHM_BASE: binaryMath(pn); break;
        case Code::OP_LOGICAL_AND: logicalAnd(pn); break;
        case Code::OP_LOGICAL_NOT: logicalNot(pn); break;
        case Code::OP_LOGICAL_OR: logicalOr(pn); break;
        case Code::OP_MODULUS: binaryMath(pn); break;
        case Code::OP_MULTIPLICATION: multiplication(pn); break;
        case Code::OP_NATURAL_LOG: unaryMath(pn); break;
        case Code::OP_NOT_EQUAL: equality<false>(pn); break;
        case Code::OP_POWER: binaryMath(pn); break;
        case Code::OP_PRINT: print(pn); break;
        case Code::OP_PRODUCT: bigOp<false>(pn); break;
        case Code::OP_REASSIGN: reassign(pn); break;
        case Code::OP_RETURN: returnStmt(pn); break;
        case Code::OP_RETURN_EMPTY: return_value = ValueSystem::UNKNOWN; flow = ControlFlow::Return; break;
        case Code::OP_ROOT: binaryMath(pn); break;
        case Code::OP_SECANT: unaryMath(pn); break;
        case Code::OP_SETTINGS_UPDATE: break;  // EVENTUALLY: assert(false);
        case Code::OP_SIGN_FUNCTION: unaryMath(pn); break;
        case Code::OP_SINE: unaryMath(pn); break;
        case Code::OP_SQRT: unaryMath(pn); break;
        case Code::OP_SUBTRACTION: subtraction(pn); break;
        case Code::OP_SUMMATION: bigOp<true>(pn); break;
        case Code::OP_SWITCH: switchStmt(pn); break;
        case Code::OP_SYM: break;  // EVENTUALLY: assert(false);
        case Code::OP_TANGENT: unaryMath(pn); break;
        case Code::OP_UNARY_MINUS: negate(pn); break;
        case Code::OP_VALUE: stack.push_back(ast.getValueIndex(pn));
            {
                std::string str;
                vs.writeValue(ast.getValueIndex(pn), str);
                std::cout << "Push " << str << " on slot " << stack.size()-1 << " from " << ast.getSelection(pn).str() << std::endl;
            }
            break;
        case Code::OP_WHILE: whileStmt(pn); break;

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
    assert(ast.getOp(pn) == Code::OP_MULTIPLICATION ||
           ast.getOp(pn) == Code::OP_IMPLICIT_MULTIPLY ||
           ast.getOp(pn) == Code::OP_CROSS);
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
        const ComplexSupportOption complex_opt = ast.getMathComplexOption(pn);
        if(const char* dom_err = vs.checkUnaryMathDomain(ast.getOp(pn), val, complex_opt))
            error(ast.getSelection(pn), dom_err);
        const ValueIndex res = vs.unaryScalarMath(ast.getOp(pn), val, ast.getMathRationalOption(pn));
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
        const ComplexSupportOption complex_opt = ast.getMathComplexOption(pn);
        const ZeroToZeroPowerOption zero_pow_opt = ast.getMathZeroPowOption(pn);
        if(const char* dom_err = vs.checkBinaryMathDomain(op, lhs, rhs, complex_opt, zero_pow_opt))
            error(ast.getSelection(pn), dom_err);
        const ValueIndex res = vs.binaryScalarMath(op, lhs, rhs, ast.getMathRationalOption(pn), zero_pow_opt);
        if(vs.isNan(res)) error(ast.getSelection(pn), "Math domain error");
        stack.push_back(res);
    }else{
        error(ast.getSelection(pn), "Runtime math function not implemented for this type");
    }
}

template<bool IsSum>
void VirtualMachine::bigOp(ParseNode pn) {
    assert(ast.getOp(pn) == (IsSum ? Code::OP_SUMMATION : Code::OP_PRODUCT));
    ParseNode assign = ast.arg<0>(pn);
    execute(ast.rhs(assign));
    const ValueIndex start_val = pop();
    execute(ast.arg<1>(pn));
    const ValueIndex stop_val = pop();

    int64_t start = 0, stop = 0;
    if(!vs.extractInt64(start_val, start) || !vs.extractInt64(stop_val, stop))
        error(ast.getSelection(pn), IsSum ? "Summation bounds must be integers" : "Product bounds must be integers");

    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
    ValueIndex acc = IsSum ? vs.createInt64(0) : ValueSystem::ONE;

    const size_t base = stack.size();
    stack.push_back(start_val);
    for(int64_t i = start; i <= stop; i++){
        stack[base] = vs.createInt64(i);
        execute(ast.arg<2>(pn));
        const ValueIndex term = pop();
        acc = IsSum ? vs.addScalar(acc, term, rat_opt) : vs.mulScalar(acc, term, rat_opt);
        if(i == stop) break;
    }
    stack.resize(base);
    stack.push_back(acc);
}

void VirtualMachine::block(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_BLOCK);
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        execute(ast.arg(pn, i));
        if(flow != ControlFlow::Normal) break;
    }
}

void VirtualMachine::lexicalScope(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LEXICAL_SCOPE);
    const size_t base = stack.size();
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i < nargs; i++){
        execute(ast.arg(pn, i));
        if(flow != ControlFlow::Normal) break;
    }
    stack.resize(base);
}

void VirtualMachine::reassign(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_REASSIGN);
    execute(ast.rhs(pn));
    const ValueIndex val = pop();
    const ParseNode lhs = ast.lhs(pn);
    assert(ast.getOp(lhs) == Code::OP_IDENTIFIER);
    const size_t slot = resolveSlot(lhs);
    assert(slot < stack.size());
    stack[slot] = val;
}

void VirtualMachine::ifStmt(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_IF || op == Code::OP_IF_ELSE);
    execute(ast.arg<0>(pn));
    const ValueIndex cond = pop();
    if(vs.isTrue(cond)){
        const size_t base = stack.size();
        execute(ast.arg<1>(pn));
        stack.resize(base);
    }else if(vs.isFalse(cond)){
        if(op == Code::OP_IF_ELSE){
            const size_t base = stack.size();
            execute(ast.arg<2>(pn));
            stack.resize(base);
        }
    }else{
        error(ast.getSelection(ast.arg<0>(pn)), "IF condition did not evaluate to Boolean");
    }
}

void VirtualMachine::whileStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_WHILE);
    for(;;){
        execute(ast.arg<0>(pn));
        const ValueIndex cond = pop();
        if(vs.isFalse(cond)) break;
        if(!vs.isTrue(cond)) error(ast.getSelection(ast.arg<0>(pn)), "WHILE condition did not evaluate to Boolean");

        const size_t base = stack.size();
        execute(ast.arg<1>(pn));
        stack.resize(base);

        if(flow == ControlFlow::Break){
            flow = ControlFlow::Normal;
            break;
        }
        if(flow == ControlFlow::Continue){
            flow = ControlFlow::Normal;
        }else if(flow == ControlFlow::Return){
            break;
        }
    }
}

void VirtualMachine::forStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_FOR);
    const size_t outer_base = stack.size();
    execute(ast.arg<0>(pn));
    for(;;){
        execute(ast.arg<1>(pn));
        const ValueIndex cond = pop();
        if(vs.isFalse(cond)) break;
        if(!vs.isTrue(cond)) error(ast.getSelection(ast.arg<1>(pn)), "FOR condition did not evaluate to Boolean");

        const size_t body_base = stack.size();
        execute(ast.arg<3>(pn));
        stack.resize(body_base);

        if(flow == ControlFlow::Break){
            flow = ControlFlow::Normal;
            break;
        }
        if(flow == ControlFlow::Continue){
            flow = ControlFlow::Normal;
        }else if(flow == ControlFlow::Return){
            break;
        }
        execute(ast.arg<2>(pn));
    }
    stack.resize(outer_base);
}

void VirtualMachine::switchStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SWITCH);
    execute(ast.arg<0>(pn));
    const ValueIndex key = pop();

    const size_t nargs = ast.getNumArgs(pn);
    size_t match_idx = nargs;
    size_t default_idx = nargs;
    for(size_t i = 1; i < nargs; i++){
        ParseNode clause = ast.arg(pn, i);
        if(clause == nullptr) continue;
        const Code::Op clause_op = ast.getOp(clause);
        if(clause_op == Code::OP_CASE){
            execute(ast.lhs(clause));
            const ValueIndex case_key = pop();
            const ValueIndex eq = vs.compareEquality(key, case_key, true);
            if(eq == ValueSystem::TRUE){
                match_idx = i;
                break;
            }
        }else if(clause_op == Code::OP_DEFAULT){
            default_idx = i;
        }
    }

    size_t exec_idx = (match_idx < nargs) ? match_idx : default_idx;
    while(exec_idx < nargs){
        ParseNode clause = ast.arg(pn, exec_idx);
        if(clause != nullptr){
            if(ParseNode body = ast.rhs(clause)){
                const size_t base = stack.size();
                execute(body);
                stack.resize(base);
                return;
            }
        }
        ++exec_idx;
    }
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

void VirtualMachine::call(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    static constexpr size_t MAX_CALL_DEPTH = 1024;
    if(call_depth >= MAX_CALL_DEPTH)
        error(ast.getSelection(pn), "Maximum recursion depth exceeded");

    ParseNode called = ast.arg<0>(pn);
    ParseNode fn = (called != nullptr && ast.getOp(called) == Code::OP_IDENTIFIER)
        ? ast.getNodeRef(called) : nullptr;
    if(fn == nullptr || ast.getOp(fn) != Code::OP_ALGORITHM)
        error(ast.getSelection(pn), "Indirect/closure function calls are not yet implemented");

    ParseNode params = ast.paramList(fn);
    const size_t nparams = (params != nullptr) ? ast.getNumArgs(params) : 0;
    const size_t nargs = ast.getNumArgs(pn) - 1;
    const size_t npos = ast.getNumPositionalArgs(pn);

    std::vector<ValueIndex> bound(nparams, ValueSystem::UNKNOWN);

    // Evaluate positional arguments in caller's frame
    for(size_t i = 0; i < npos; i++){
        execute(ast.arg(pn, i + 1));
        bound[i] = pop();
    }

    // Evaluate keyword arguments in caller's frame
    for(size_t i = npos; i < nargs; i++){
        ParseNode kwarg = ast.arg(pn, i + 1);
        assert(ast.getOp(kwarg) == Code::OP_EQUAL);
        const Typeset::Selection& kw_sel = ast.getSelection(ast.lhs(kwarg));
        execute(ast.rhs(kwarg));
        const ValueIndex val = pop();

        for(size_t j = npos; j < nparams; j++){
            ParseNode id = ast.arg(params, j);
            if(ast.getOp(id) == Code::OP_EQUAL) id = ast.lhs(id);
            if(ast.getOp(id) == Code::OP_IN) id = ast.lhs(id);
            if(ast.getSelection(id) == kw_sel){
                bound[j] = val;
                break;
            }
        }
    }

    // Fill remaining unbound parameters from defaults
    for(size_t j = 0; j < nparams; j++){
        if(bound[j] != ValueSystem::UNKNOWN) continue;
        ParseNode param = ast.arg(params, j);
        if(param == nullptr || ast.getOp(param) != Code::OP_EQUAL)
            error(ast.getSelection(pn), "Missing required argument in function call");
        execute(ast.rhs(param));
        bound[j] = pop();
    }

    const size_t saved_frame_base = frame_base;
    frame_base = stack.size();
    for(ValueIndex v : bound) stack.push_back(v);

    call_depth++;
    execute(ast.body(fn));
    call_depth--;

    const ValueIndex ret = (flow == ControlFlow::Return) ? return_value : ValueSystem::UNKNOWN;
    flow = ControlFlow::Normal;
    return_value = ValueSystem::UNKNOWN;

    stack.resize(frame_base);
    frame_base = saved_frame_base;
    stack.push_back(ret);
}

void VirtualMachine::returnStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RETURN);
    execute(ast.child(pn));
    return_value = pop();
    flow = ControlFlow::Return;
}

void VirtualMachine::readStack(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTIFIER);
    const size_t slot = resolveSlot(pn);
    assert(slot < stack.size());

    std::cout << "Read stack slot " << slot << std::endl;

    stack.push_back(stack[slot]);
}

size_t VirtualMachine::resolveSlot(ParseNode id) const noexcept {
    const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(id));
    return (encoded & Code::ParseTree::LOCAL_SLOT_BIT)
        ? (frame_base + (encoded & ~Code::ParseTree::LOCAL_SLOT_BIT))
        : encoded;
}

ValueIndex VirtualMachine::pop() noexcept {
    ValueIndex value = stack.back();
    stack.pop_back();
    return value;
}

}
