#include "forscape_vm.h"
#include "forscape_parse_tree.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <algorithm>
#include <cmath>
#include <span>

namespace Forscape {

VirtualMachine::VirtualMachine(Code::ParseTree& ast, TypeSystem& ts, ValueSystem& vs, ProgramData& data) noexcept
    : ast(ast), ts(ts), vs(vs), data(data) {}

void VirtualMachine::run() {
    if(ast.getOp(ast.root) == Code::OP_BLOCK &&
       ast.getNumArgs(ast.root) == 1 &&
       ast.getOp(ast.arg<0>(ast.root)) == Code::OP_EXPR_STMT){
        execute(ast.child(ast.arg<0>(ast.root)));
        const ValueIndex val = pop();
        if(val != ValueSystem::UNKNOWN){
            auto* str = new std::string();
            vs.writeValue(val, *str, ContextPrint);
            Message msg;
            msg.type = MT_Print;
            msg.payload.str = str;
            data.msg_queue.enqueue(msg);
        }
        return;
    }
    execute(ast.root);
}

void VirtualMachine::runProgram(std::shared_ptr<ProgramData> program_data) {
    try {
        VirtualMachine vm(program_data->ast, program_data->ts, program_data->vs, *program_data);
        vm.run();

        program_data->msg_queue.enqueue(Message(MT_ProgramFinished));
    }catch(const RuntimeError&){
        // Error reporting to the main thread is handled before throwing RuntimeError.
    }catch(const ProgramStopped&){
        program_data->msg_queue.enqueue(Message(MT_ProgramStopped));
    }
}

void VirtualMachine::execute(ParseNode pn) {
    assert(pn != nullptr);
    data.checkStop();

    switch(ast.getOp(pn)){
        case Code::OP_ABS: unaryMath(pn); break;
        case Code::OP_ACCENT_HAT: hat(pn); break;
        case Code::OP_ADDITION: addition(pn); break;
        case Code::OP_ALGORITHM: algDecl(pn); break;
        case Code::OP_APPROX: approxComparison<true>(pn); break;
        case Code::OP_ARCCOSECANT: unaryMath(pn); break;
        case Code::OP_ARCCOSINE: unaryMath(pn); break;
        case Code::OP_ARCCOTANGENT: unaryMath(pn); break;
        case Code::OP_ARCSECANT: unaryMath(pn); break;
        case Code::OP_ARCSINE: unaryMath(pn); break;
        case Code::OP_ARCTANGENT: unaryMath(pn); break;
        case Code::OP_ASSERT: assertStmt(pn); break;
        case Code::OP_BIJECTIVE_MAPPING: vee(pn); break;
        case Code::OP_BINOMIAL: binaryMath(pn); break;
        case Code::OP_BLOCK: block(pn); break;
        case Code::OP_BREAK: flow = ControlFlow::Break; break;
        case Code::OP_CALL: call(pn); break;
        case Code::OP_CASES: casesExpr(pn); break;
        case Code::OP_CEIL: unaryMath(pn); break;
        case Code::OP_COLS: matrixDimQuery(pn); break;
        case Code::OP_COMP_ERR_FUNC: unaryMath(pn); break;
        case Code::OP_CONTINUE: flow = ControlFlow::Continue; break;
        case Code::OP_COSECANT: unaryMath(pn); break;
        case Code::OP_COSINE: unaryMath(pn); break;
        case Code::OP_COTANGENT: unaryMath(pn); break;
        case Code::OP_CROSS: crossProduct(pn); break;
        case Code::OP_DEFINITE_INTEGRAL: definiteIntegral(pn); break;
        case Code::OP_DERIVATIVE: derivative(pn); break;
        case Code::OP_DIVIDE: division(pn); break;
        case Code::OP_DOT: dotProduct(pn); break;
        case Code::OP_ELEMENTWISE_ASSIGNMENT: elementwiseAssignment(pn); break;
        case Code::OP_EQUAL: equalDecl(pn); break;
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
        case Code::OP_IDENTITY_AUTOSIZE: identityAutosize(pn); break;
        case Code::OP_IDENTITY_MATRIX: sizedMatrix(pn); break;
        case Code::OP_IF: ifStmt(pn); break;
        case Code::OP_IF_ELSE: ifStmt(pn); break;
        case Code::OP_IMPLICIT_MULTIPLY: multiplication(pn); break;
        case Code::OP_LAMBDA: lambdaExpr(pn); break;
        case Code::OP_LENGTH: matrixDimQuery(pn); break;
        case Code::OP_LESS: ordering<false>(pn); break;
        case Code::OP_LET: letDecl(pn); break;
        case Code::OP_LEXICAL_SCOPE: lexicalScope(pn); break;
        case Code::OP_LOGARITHM: unaryMath(pn); break;
        case Code::OP_LOGARITHM_BASE: binaryMath(pn); break;
        case Code::OP_LOGICAL_AND: logicalAnd(pn); break;
        case Code::OP_LOGICAL_NOT: logicalNot(pn); break;
        case Code::OP_LOGICAL_OR: logicalOr(pn); break;
        case Code::OP_MATRIX: matrixLiteral(pn); break;
        case Code::OP_MODULUS: binaryMath(pn); break;
        case Code::OP_MULTIPLICATION: multiplication(pn); break;
        case Code::OP_NATURAL_LOG: unaryMath(pn); break;
        case Code::OP_NORM: normExpr(pn); break;
        case Code::OP_NORM_1: normExpr(pn); break;
        case Code::OP_NORM_INFTY: normExpr(pn); break;
        case Code::OP_NORM_p: normExpr(pn); break;
        case Code::OP_NOT_APPROX: approxComparison<false>(pn); break;
        case Code::OP_NOT_EQUAL: equality<false>(pn); break;
        case Code::OP_ONES_MATRIX: sizedMatrix(pn); break;
        case Code::OP_PARTIAL: derivative(pn); break;
        case Code::OP_POWER: binaryMath(pn); break;
        case Code::OP_PRINT: print(pn); break;
        case Code::OP_PRODUCT: bigOp<false>(pn); break;
        case Code::OP_PSEUDO_INVERSE: pseudoInverse(pn); break;
        case Code::OP_RANGED_FOR: rangedForStmt(pn); break;
        case Code::OP_REASSIGN: reassign(pn); break;
        case Code::OP_RETURN: returnStmt(pn); break;
        case Code::OP_RETURN_EMPTY: return_value = ValueSystem::UNKNOWN; flow = ControlFlow::Return; break;
        case Code::OP_ROOT: binaryMath(pn); break;
        case Code::OP_ROWS: matrixDimQuery(pn); break;
        case Code::OP_SECANT: unaryMath(pn); break;
        case Code::OP_SETTINGS_UPDATE: break;  // EVENTUALLY: assert(false);
        case Code::OP_SIGN_FUNCTION: unaryMath(pn); break;
        case Code::OP_SINE: unaryMath(pn); break;
        case Code::OP_SQRT: unaryMath(pn); break;
        case Code::OP_SUBSCRIPT_ACCESS: subscriptAccess(pn); break;
        case Code::OP_SUBTRACTION: subtraction(pn); break;
        case Code::OP_SUMMATION: bigOp<true>(pn); break;
        case Code::OP_SWITCH: switchStmt(pn); break;
        case Code::OP_SYM: break;  // EVENTUALLY: assert(false);
        case Code::OP_TANGENT: unaryMath(pn); break;
        case Code::OP_TRANSPOSE: transpose(pn); break;
        case Code::OP_UNARY_MINUS: negate(pn); break;
        case Code::OP_UNIT_VECTOR: unitVector(pn); break;
        case Code::OP_VALUE: stack.push_back(ast.getValueIndex(pn)); break;
        case Code::OP_WHILE: whileStmt(pn); break;
        case Code::OP_ZERO_MATRIX: sizedMatrix(pn); break;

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

    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
    const TypeIndex inferred = ast.getInferredType(pn);
    const TypeKindIndex kind = ts.getTypeKindIndex(inferred);
    ValueIndex result = ValueSystem::UNKNOWN;

    auto unwrap1x1 = [&](ValueIndex v) noexcept {
        if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
            return vs.readMatrix(v).elems[0];
        return v;
    };

    auto isScalarLike = [&](ValueIndex v) noexcept {
        const ValueType vt = vs.getType(v);
        return vt == VT_CasNode || vt == VT_Dual;
    };

    bool has_auto_id = false;
    for(size_t i = 0; i < nargs; i++){
        if(vs.getType(stack[base + i]) == VT_AutoIdentity){ has_auto_id = true; break; }
    }

    if(has_auto_id){
        result = stack[base];
        for(size_t i = 1; i < nargs; i++){
            const ValueIndex rhs = stack[base + i];
            const ValueType lt = vs.getType(result);
            const ValueType rt = vs.getType(rhs);
            if(lt == VT_AutoIdentity && rt == VT_AutoIdentity){
                result = vs.createAutoIdentity(vs.addScalar(vs.readAutoIdentityScale(result), vs.readAutoIdentityScale(rhs), rat_opt));
            }else if(lt == VT_AutoIdentity){
                result = vs.addAutoIdentity(rhs, vs.readAutoIdentityScale(result), rat_opt);
            }else if(rt == VT_AutoIdentity){
                result = vs.addAutoIdentity(result, vs.readAutoIdentityScale(rhs), rat_opt);
            }else if(lt == VT_Matrix && rt == VT_Matrix){
                result = vs.addMatrix(result, rhs, rat_opt);
            }else{
                result = vs.addScalar(unwrap1x1(result), unwrap1x1(rhs), rat_opt);
            }
            if(result == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '+'");
        }
    }else if(kind == TKI_Scalar){
        for(size_t i = 0; i < nargs; i++) stack[base + i] = unwrap1x1(stack[base + i]);
        result = vs.addScalars(std::span<const ValueIndex>(stack.data() + base, nargs), rat_opt);
    }else if(kind == TKI_String){
        result = vs.concatStrings(std::span<const ValueIndex>(stack.data() + base, nargs));
    }else if(ts.isMatrix(inferred) || (kind == TKI_Unknown && vs.getType(stack[base]) == VT_Matrix)){
        result = stack[base];
        for(size_t i = 1; i < nargs; i++){
            const ValueIndex rhs = stack[base + i];
            if(vs.getType(result) == VT_Matrix && vs.getType(rhs) == VT_Matrix){
                result = vs.addMatrix(result, rhs, rat_opt);
                if(result == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '+'");
            }else{
                result = vs.addScalar(unwrap1x1(result), unwrap1x1(rhs), rat_opt);
            }
        }
    }else if(kind == TKI_Unknown){
        const ValueType vt = vs.getType(stack[base]);
        if(isScalarLike(stack[base])){
            for(size_t i = 0; i < nargs; i++) stack[base + i] = unwrap1x1(stack[base + i]);
            result = vs.addScalars(std::span<const ValueIndex>(stack.data() + base, nargs), rat_opt);
        }else if(vt == VT_String){
            result = vs.concatStrings(std::span<const ValueIndex>(stack.data() + base, nargs));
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
    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);

    auto unwrap1x1 = [&](ValueIndex v) noexcept {
        if(vs.getType(v) == VT_Matrix && vs.readMatrix(v).rows == 1 && vs.readMatrix(v).cols == 1)
            return vs.readMatrix(v).elems[0];
        return v;
    };

    const TypeIndex inferred = ast.getInferredType(pn);
    const TypeKindIndex kind = ts.getTypeKindIndex(inferred);
    auto isScalarLike = [&](ValueIndex v) noexcept {
        const ValueType vt = vs.getType(v);
        return vt == VT_CasNode || vt == VT_Dual;
    };
    if(vs.getType(rhs) == VT_AutoIdentity){
        const ValueIndex res = vs.addAutoIdentity(lhs, vs.negScalar(vs.readAutoIdentityScale(rhs), rat_opt), rat_opt);
        if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '-'");
        stack.push_back(res);
    }else if(vs.getType(lhs) == VT_AutoIdentity){
        const ValueIndex neg_rhs = (vs.getType(rhs) == VT_Matrix) ? vs.negMatrix(rhs, rat_opt) : vs.negScalar(rhs, rat_opt);
        const ValueIndex res = vs.addAutoIdentity(neg_rhs, vs.readAutoIdentityScale(lhs), rat_opt);
        if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '-'");
        stack.push_back(res);
    }else if(kind == TKI_Scalar){
        stack.push_back(vs.subScalar(unwrap1x1(lhs), unwrap1x1(rhs), rat_opt));
    }else if(vs.getType(lhs) == VT_Matrix && vs.getType(rhs) == VT_Matrix){
        const ValueIndex res = vs.subMatrix(lhs, rhs, rat_opt);
        if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '-'");
        stack.push_back(res);
    }else if(isScalarLike(unwrap1x1(lhs)) && isScalarLike(unwrap1x1(rhs))){
        stack.push_back(vs.subScalar(unwrap1x1(lhs), unwrap1x1(rhs), rat_opt));
    }else{
        error(ast.getSelection(pn), "Runtime '-' not implemented for this type");
    }
}

void VirtualMachine::negate(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNARY_MINUS);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);

    if(vs.getType(val) == VT_Matrix){
        stack.push_back(vs.negMatrix(val, rat_opt));
    }else if(vs.getType(val) == VT_CasNode || vs.getType(val) == VT_Dual){
        stack.push_back(vs.negScalar(val, rat_opt));
    }else if(vs.getType(val) == VT_AutoIdentity){
        stack.push_back(vs.createAutoIdentity(vs.negScalar(vs.readAutoIdentityScale(val), rat_opt)));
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

    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
    bool has_matrix_or_id = false;
    for(size_t i = 0; i < nargs; i++){
        const ValueType vt = vs.getType(stack[base + i]);
        if(vt == VT_Matrix || vt == VT_AutoIdentity){ has_matrix_or_id = true; break; }
    }

    ValueIndex result = ValueSystem::UNKNOWN;
    if(!has_matrix_or_id){
        const ValueType vt0 = vs.getType(stack[base]);
        if(vt0 == VT_CasNode || vt0 == VT_Dual){
            result = vs.mulScalars(std::span<const ValueIndex>(stack.data() + base, nargs), rat_opt);
        }else{
            error(ast.getSelection(pn), "Runtime '*' not implemented for this type");
        }
    }else{
        auto isScalarLike = [](ValueType vt) noexcept { return vt == VT_CasNode || vt == VT_Dual; };
        result = stack[base];
        for(size_t i = 1; i < nargs; i++){
            const ValueIndex rhs = stack[base + i];
            const ValueType lt = vs.getType(result);
            const ValueType rt = vs.getType(rhs);
            if(lt == VT_Matrix && rt == VT_Matrix){
                result = vs.mulMatrix(result, rhs, rat_opt);
                if(result == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Matrix dimension mismatch in '*'");
            }else if(isScalarLike(lt) && rt == VT_Matrix){
                result = vs.mulScalarMatrix(result, rhs, rat_opt);
            }else if(lt == VT_Matrix && isScalarLike(rt)){
                result = vs.mulScalarMatrix(rhs, result, rat_opt);
            }else if(isScalarLike(lt) && rt == VT_AutoIdentity){
                result = vs.createAutoIdentity(vs.mulScalar(result, vs.readAutoIdentityScale(rhs), rat_opt));
            }else if(lt == VT_AutoIdentity && isScalarLike(rt)){
                result = vs.createAutoIdentity(vs.mulScalar(vs.readAutoIdentityScale(result), rhs, rat_opt));
            }else if(lt == VT_Matrix && rt == VT_AutoIdentity){
                result = vs.mulScalarMatrix(vs.readAutoIdentityScale(rhs), result, rat_opt);
            }else if(lt == VT_AutoIdentity && rt == VT_Matrix){
                result = vs.mulScalarMatrix(vs.readAutoIdentityScale(result), rhs, rat_opt);
            }else if(isScalarLike(lt) && isScalarLike(rt)){
                result = vs.mulScalar(result, rhs, rat_opt);
            }else{
                error(ast.getSelection(pn), "Runtime '*' not implemented for this type");
            }
        }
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
    ValueIndex rhs = pop();
    ValueIndex lhs = pop();
    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);

    if(vs.getType(rhs) == VT_Matrix && vs.readMatrix(rhs).rows == 1 && vs.readMatrix(rhs).cols == 1)
        rhs = vs.readMatrix(rhs).elems[0];

    const ValueType lt = vs.getType(lhs);
    const ValueType rt = vs.getType(rhs);
    const bool lhs_scalar = (lt == VT_CasNode || lt == VT_Dual);
    const bool rhs_scalar = (rt == VT_CasNode || rt == VT_Dual);
    if(lt == VT_Matrix && rhs_scalar){
        if(vs.isNumericZero(rhs)) error(ast.getSelection(pn), "Division by zero");
        stack.push_back(vs.divMatrixScalar(lhs, rhs, rat_opt));
    }else if(lhs_scalar && rhs_scalar){
        if(vs.isNumericZero(rhs)) error(ast.getSelection(pn), "Division by zero");
        stack.push_back(vs.divScalar(lhs, rhs, rat_opt));
    }else{
        error(ast.getSelection(pn), "Runtime '/' not implemented for this type");
    }
}

void VirtualMachine::matrixLiteral(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_MATRIX);
    const size_t nrows = ast.matrixRows(pn);
    const size_t ncols = ast.matrixCols(pn);
    const size_t nargs = nrows * ncols;
    assert(nargs == ast.getNumArgs(pn));

    const size_t base = stack.size();
    for(size_t i = 0; i < nargs; i++) execute(ast.arg(pn, i));

    const ValueIndex result = vs.createBlockMatrix(
        nrows, ncols, std::span<const ValueIndex>(stack.data() + base, nargs));
    stack.resize(base);
    if(result == ValueSystem::UNKNOWN)
        error(ast.getSelection(pn), "Block matrix dimension mismatch");
    stack.push_back(result);
}

void VirtualMachine::sizedMatrix(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_IDENTITY_MATRIX || op == Code::OP_ZERO_MATRIX || op == Code::OP_ONES_MATRIX);
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex c_val = pop();
    const ValueIndex r_val = pop();

    int64_t r = 0, c = 0;
    if(!vs.extractInt64(r_val, r) || !vs.extractInt64(c_val, c) || r < 1 || c < 1)
        error(ast.getSelection(pn), "Matrix dimensions must be positive integers");

    const size_t ur = static_cast<size_t>(r);
    const size_t uc = static_cast<size_t>(c);
    if(op == Code::OP_IDENTITY_MATRIX) stack.push_back(vs.createIdentityMatrix(ur, uc));
    else if(op == Code::OP_ZERO_MATRIX) stack.push_back(vs.createZeroMatrix(ur, uc));
    else stack.push_back(vs.createMatrix(ur, uc, std::vector<ValueIndex>(ur * uc, ValueSystem::ONE)));
}

void VirtualMachine::identityAutosize(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_IDENTITY_AUTOSIZE);
    const TypeIndex t = ast.getInferredType(pn);
    int64_t r = 0, c = 0;
    if(ts.isMatrix(t) && vs.extractInt64(ts.matRows(t), r) && vs.extractInt64(ts.matCols(t), c) && r >= 0 && c >= 0){
        stack.push_back(vs.createIdentityMatrix(static_cast<size_t>(r), static_cast<size_t>(c)));
    }else{
        stack.push_back(vs.createAutoIdentity(ValueSystem::ONE));
    }
}

void VirtualMachine::transpose(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_TRANSPOSE);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    if(vs.getType(val) == VT_Matrix) stack.push_back(vs.transposeMatrix(val));
    else if(vs.getType(val) == VT_CasNode) stack.push_back(val);
    else error(ast.getSelection(pn), "Runtime transpose not implemented for this type");
}

void VirtualMachine::hat(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ACCENT_HAT);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    if(vs.getType(val) != VT_Matrix) error(ast.getSelection(pn), "Hat operator requires a 3D or 6D vector");
    const auto& m = vs.readMatrix(val);
    const size_t n = m.elems.size();
    const ValueIndex zero = vs.createInt64(0);
    if((m.rows == 1 || m.cols == 1) && n == 3){
        const ValueIndex v0 = m.elems[0], v1 = m.elems[1], v2 = m.elems[2];
        const ValueIndex nv0 = vs.negScalar(v0), nv1 = vs.negScalar(v1), nv2 = vs.negScalar(v2);
        stack.push_back(vs.createMatrix(3, 3, {
            zero, nv2,  v1,
            v2,   zero, nv0,
            nv1,  v0,   zero
        }));
    }else if((m.rows == 1 || m.cols == 1) && n == 6){
        const ValueIndex u0 = m.elems[0], u1 = m.elems[1], u2 = m.elems[2];
        const ValueIndex w0 = m.elems[3], w1 = m.elems[4], w2 = m.elems[5];
        const ValueIndex nw0 = vs.negScalar(w0), nw1 = vs.negScalar(w1), nw2 = vs.negScalar(w2);
        stack.push_back(vs.createMatrix(4, 4, {
            zero, nw2,  w1,   u0,
            w2,   zero, nw0,  u1,
            nw1,  w0,   zero, u2,
            zero, zero, zero, zero
        }));
    }else{
        error(ast.getSelection(pn), "Hat operator requires a 3D or 6D vector");
    }
}

void VirtualMachine::vee(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_BIJECTIVE_MAPPING);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    if(vs.getType(val) != VT_Matrix) error(ast.getSelection(pn), "Inverse hat (vee) operator requires a 3×3 or 4×4 matrix");
    const auto& m = vs.readMatrix(val);
    if(m.rows == 3 && m.cols == 3){
        stack.push_back(vs.createMatrix(3, 1, { m.elems[7], m.elems[2], m.elems[3] }));
    }else if(m.rows == 4 && m.cols == 4){
        stack.push_back(vs.createMatrix(6, 1, {
            m.elems[3], m.elems[7], m.elems[11], m.elems[9], m.elems[2], m.elems[4]
        }));
    }else{
        error(ast.getSelection(pn), "Inverse hat (vee) operator requires a 3×3 or 4×4 matrix");
    }
}

void VirtualMachine::unitVector(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_UNIT_VECTOR);
    execute(ast.arg<0>(pn));
    const ValueIndex e_val = pop();
    execute(ast.arg<1>(pn));
    const ValueIndex r_val = pop();
    execute(ast.arg<2>(pn));
    const ValueIndex c_val = pop();

    int64_t idx = 0, r = 0, c = 0;
    if(!vs.extractInt64(e_val, idx) || !vs.extractInt64(r_val, r) || !vs.extractInt64(c_val, c))
        error(ast.getSelection(pn), "Unit vector dimensions and index must be integers");
    if(r <= 0 || c <= 0 || (r != 1 && c != 1))
        error(ast.getSelection(pn), "Unit vector must be a positive row or column vector");
    const int64_t len = r * c;
    if(idx < 0 || idx >= len)
        error(ast.getSelection(pn), "Unit vector index out of range");

    std::vector<ValueIndex> elems(static_cast<size_t>(len), vs.createInt64(0));
    elems[static_cast<size_t>(idx)] = ValueSystem::ONE;
    stack.push_back(vs.createMatrix(static_cast<size_t>(r), static_cast<size_t>(c), std::move(elems)));
}

void VirtualMachine::pseudoInverse(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_PSEUDO_INVERSE);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    if(vs.getType(val) != VT_Matrix) error(ast.getSelection(pn), "Pseudoinverse requires a matrix");
    const ValueIndex res = vs.pseudoInverseMatrix(val);
    if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Failed to compute pseudoinverse");
    stack.push_back(res);
}

void VirtualMachine::dotProduct(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DOT);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);
    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);

    execute(ast.arg<0>(pn));
    ValueIndex acc = pop();
    for(size_t i = 1; i < nargs; i++){
        execute(ast.arg(pn, i));
        const ValueIndex rhs = pop();
        const bool acc_s = (vs.getType(acc) == VT_CasNode || vs.getType(acc) == VT_Dual);
        const bool rhs_s = (vs.getType(rhs) == VT_CasNode || vs.getType(rhs) == VT_Dual);
        if(vs.getType(acc) == VT_Matrix && vs.getType(rhs) == VT_Matrix){
            acc = vs.dotMatrix(acc, rhs, rat_opt);
            if(acc == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Vector dimension mismatch in dot product");
        }else if(acc_s && rhs_s){
            acc = vs.mulScalar(acc, rhs, rat_opt);
        }else{
            error(ast.getSelection(pn), "Runtime dot product not implemented for this type");
        }
    }
    stack.push_back(acc);
}

void VirtualMachine::crossProduct(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CROSS);
    const size_t nargs = ast.getNumArgs(pn);
    assert(nargs >= 2);
    const size_t base = stack.size();
    for(size_t i = 0; i < nargs; i++) execute(ast.arg(pn, i));

    const RationalConversionOption rat_opt = ast.getRationalConversionOption(pn);
    if(vs.getType(stack[base]) == VT_Matrix){
        ValueIndex acc = stack[base];
        for(size_t i = 1; i < nargs; i++){
            acc = vs.crossMatrix(acc, stack[base + i], rat_opt);
            if(acc == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Cross product requires 3D vectors");
        }
        stack.resize(base);
        stack.push_back(acc);
        return;
    }

    ValueIndex res = vs.mulScalars(std::span<const ValueIndex>(stack.data() + base, nargs), rat_opt);
    stack.resize(base);
    stack.push_back(res);
}

void VirtualMachine::matrixDimQuery(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_ROWS || op == Code::OP_COLS || op == Code::OP_LENGTH);
    execute(ast.child(pn));
    const ValueIndex val = pop();
    if(vs.getType(val) == VT_Matrix){
        const auto& m = vs.readMatrix(val);
        if(op == Code::OP_LENGTH && m.rows > 1 && m.cols > 1)
            error(ast.getSelection(pn), "Length is only defined for vectors, not matrices");
        const size_t dim = (op == Code::OP_ROWS) ? m.rows
                         : (op == Code::OP_COLS) ? m.cols
                         : std::max(m.rows, m.cols);
        stack.push_back(vs.createInt64(static_cast<int64_t>(dim)));
    }else if(op == Code::OP_LENGTH && vs.getType(val) == VT_String){
        stack.push_back(vs.createInt64(static_cast<int64_t>(vs.readString(val).size())));
    }else if(vs.getType(val) == VT_CasNode || vs.getType(val) == VT_Dual){
        stack.push_back(ValueSystem::ONE);
    }else{
        error(ast.getSelection(pn), "Expected matrix operand");
    }
}

template<bool IsApprox>
void VirtualMachine::approxComparison(ParseNode pn) {
    assert(ast.getOp(pn) == (IsApprox ? Code::OP_APPROX : Code::OP_NOT_APPROX));
    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();
    const ValueIndex res = vs.compareApprox(lhs, rhs, IsApprox);
    if(res == ValueSystem::UNKNOWN)
        error(ast.getSelection(pn), "Runtime approximate comparison not implemented for these types");
    stack.push_back(res);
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

    if(vs.getType(val) == VT_Matrix && (ast.getOp(pn) == Code::OP_ABS || ast.getOp(pn) == Code::OP_EXP)){
        const ValueIndex res = (ast.getOp(pn) == Code::OP_ABS)
            ? vs.determinantMatrix(val, ast.getMathRationalOption(pn))
            : vs.expMatrix(val);
        if(res == ValueSystem::UNKNOWN)
            error(ast.getSelection(pn), ast.getOp(pn) == Code::OP_ABS
                ? "Determinant requires a square matrix"
                : "Matrix exponential requires a square matrix");
        stack.push_back(res);
        return;
    }

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    if(kind == TKI_Scalar || (kind == TKI_Unknown && (vs.getType(val) == VT_CasNode || vs.getType(val) == VT_Dual))){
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
    const Code::Op op = ast.getOp(pn);
    if(op == Code::OP_POWER && ast.getOp(ast.rhs(pn)) == Code::OP_TRANSPOSE && ast.getNumArgs(ast.rhs(pn)) == 0){
        execute(ast.lhs(pn));
        const ValueIndex val = pop();
        if(vs.getType(val) == VT_Matrix) stack.push_back(vs.transposeMatrix(val));
        else if(vs.getType(val) == VT_CasNode || vs.getType(val) == VT_Dual) stack.push_back(val);
        else error(ast.getSelection(pn), "Runtime transpose not implemented for this type");
        return;
    }

    execute(ast.lhs(pn));
    execute(ast.rhs(pn));
    const ValueIndex rhs = pop();
    const ValueIndex lhs = pop();

    if(op == Code::OP_POWER && vs.getType(lhs) == VT_Matrix){
        int64_t exp = 0;
        if(!vs.extractInt64(rhs, exp))
            error(ast.getSelection(pn), "Matrix exponent must be an integer");
        const ValueIndex res = vs.powerMatrix(lhs, exp, ast.getMathRationalOption(pn));
        if(res == ValueSystem::UNKNOWN)
            error(ast.getSelection(pn), "Matrix is singular and cannot be inverted");
        stack.push_back(res);
        return;
    }

    if(op == Code::OP_POWER && vs.getType(rhs) == VT_Matrix){
        const ValueIndex res = vs.scalarPowMatrix(lhs, rhs);
        if(res == ValueSystem::UNKNOWN)
            error(ast.getSelection(pn), "Matrix exponential requires a square matrix and positive base");
        stack.push_back(res);
        return;
    }

    const TypeKindIndex kind = ts.getTypeKindIndex(ast.getInferredType(pn));
    const bool lhs_s = (vs.getType(lhs) == VT_CasNode || vs.getType(lhs) == VT_Dual);
    const bool rhs_s = (vs.getType(rhs) == VT_CasNode || vs.getType(rhs) == VT_Dual);
    if(kind == TKI_Scalar || (kind == TKI_Unknown && lhs_s && rhs_s)){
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

void VirtualMachine::definiteIntegral(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DEFINITE_INTEGRAL);
    ParseNode var = ast.arg<0>(pn);
    ParseNode tf_node = ast.arg<1>(pn);
    ParseNode t0_node = ast.arg<2>(pn);
    ParseNode kernel = ast.arg<3>(pn);

    execute(tf_node);
    const ValueIndex tf_val = pop();
    execute(t0_node);
    const ValueIndex t0_val = pop();

    double b = 0.0, a = 0.0;
    if(!vs.extractDouble(tf_val, b) || !vs.extractDouble(t0_val, a))
        error(ast.getSelection(pn), "Definite integral bounds must be numeric scalars");
    if(!std::isfinite(a) || !std::isfinite(b))
        error(ast.getSelection(pn), "Improper (infinite) integrals are not yet supported");

    const bool b_is_dual = (vs.getType(tf_val) == VT_Dual);
    const bool a_is_dual = (vs.getType(t0_val) == VT_Dual);
    double b_dot = 0.0, a_dot = 0.0;
    if(b_is_dual) vs.extractDouble(vs.dualDot(tf_val), b_dot);
    if(a_is_dual) vs.extractDouble(vs.dualDot(t0_val), a_dot);

    const size_t base = stack.size();
    pushBinding(var, ValueSystem::UNKNOWN);

    bool is_matrix = false;
    bool has_dual = b_is_dual || a_is_dual;
    size_t mat_rows = 1, mat_cols = 1, n_elems = 0;

    auto evalPoint = [&](double x, std::vector<double>& out_val, std::vector<double>& out_dot) {
        writeSlot(var, vs.createFloat(static_cast<KiCAS2::FloatingPoint>(x)));
        execute(kernel);
        const ValueIndex r = pop();
        const ValueType rt = vs.getType(r);
        if(rt == VT_Matrix){
            const auto& m = vs.readMatrix(r);
            if(n_elems == 0){
                is_matrix = true;
                mat_rows = m.rows;
                mat_cols = m.cols;
                n_elems = m.elems.size();
            }else if(!is_matrix || m.rows != mat_rows || m.cols != mat_cols){
                error(ast.getSelection(kernel), "Integrand matrix dimensions changed during integration");
            }
            out_val.resize(n_elems);
            out_dot.assign(n_elems, 0.0);
            for(size_t i = 0; i < n_elems; i++){
                const ValueIndex e = m.elems[i];
                if(!vs.extractDouble(e, out_val[i]))
                    error(ast.getSelection(kernel), "Integrand must evaluate to real numeric values");
                if(vs.getType(e) == VT_Dual){
                    has_dual = true;
                    vs.extractDouble(vs.dualDot(e), out_dot[i]);
                }
            }
        }else if(rt == VT_CasNode || rt == VT_Dual){
            if(n_elems == 0){
                is_matrix = false;
                n_elems = 1;
            }else if(is_matrix){
                error(ast.getSelection(kernel), "Integrand type changed during integration");
            }
            out_val.resize(1);
            out_dot.assign(1, 0.0);
            if(!vs.extractDouble(r, out_val[0]))
                error(ast.getSelection(kernel), "Integrand must evaluate to real numeric values");
            if(rt == VT_Dual){
                has_dual = true;
                vs.extractDouble(vs.dualDot(r), out_dot[0]);
            }
        }else{
            error(ast.getSelection(kernel), "Integrand must evaluate to a scalar or matrix");
        }
    };

    // 15-point Gauss-Kronrod (G7-K15) nodes and weights on [-1, 1]
    static constexpr double XGK[8] = {
        0.0,
        0.207784955007898467600689403773245,
        0.405845151377397166906606412076961,
        0.586087235467691130294144838258730,
        0.741531185599394439863864773280788,
        0.864864423359769072789712788640926,
        0.949107912342758524526189684047851,
        0.991455371120812639206854697526329
    };
    static constexpr double WGK[8] = {
        0.209482141084727828012999174891714,
        0.204432940075298892414161999234649,
        0.190350578064785409913256402421014,
        0.169004726639267902826583426598550,
        0.140653259715525918745189590510238,
        0.104790010322250183839876322541518,
        0.063092092629978553290700663189204,
        0.022935322010529224963732008058970
    };
    static constexpr double WG[4] = {
        0.417959183673469387755102040816327,
        0.381830050505118944950369775488975,
        0.279705391489276667901467771423780,
        0.129484966168869693270611432679082
    };

    struct Panel {
        double lo, hi, err;
        std::vector<double> val, dot, abs_val, abs_dot;
    };

    std::vector<double> f_val, f_dot, fp_val, fp_dot, fm_val, fm_dot;

    auto evalPanel = [&](double lo, double hi) -> Panel {
        const double center = 0.5 * (lo + hi);
        const double half = 0.5 * (hi - lo);
        const double abs_half = std::abs(half);

        evalPoint(center, f_val, f_dot);
        Panel p;
        p.lo = lo;
        p.hi = hi;
        p.val.assign(n_elems, 0.0);
        p.dot.assign(n_elems, 0.0);
        p.abs_val.assign(n_elems, 0.0);
        p.abs_dot.assign(n_elems, 0.0);
        std::vector<double> g_val(n_elems, 0.0), g_dot(n_elems, 0.0);

        for(size_t i = 0; i < n_elems; i++){
            p.val[i] = WGK[0] * f_val[i];
            p.dot[i] = WGK[0] * f_dot[i];
            p.abs_val[i] = WGK[0] * std::abs(f_val[i]);
            p.abs_dot[i] = WGK[0] * std::abs(f_dot[i]);
            g_val[i] = WG[0] * f_val[i];
            g_dot[i] = WG[0] * f_dot[i];
        }

        for(size_t k = 1; k < 8; k++){
            const double dx = half * XGK[k];
            evalPoint(center + dx, fp_val, fp_dot);
            evalPoint(center - dx, fm_val, fm_dot);
            const double wk = WGK[k];
            const bool in_gauss = (k % 2 == 0);
            const double wg = in_gauss ? WG[k / 2] : 0.0;
            for(size_t i = 0; i < n_elems; i++){
                const double sv = fp_val[i] + fm_val[i];
                const double sd = fp_dot[i] + fm_dot[i];
                p.val[i] += wk * sv;
                p.dot[i] += wk * sd;
                p.abs_val[i] += wk * (std::abs(fp_val[i]) + std::abs(fm_val[i]));
                p.abs_dot[i] += wk * (std::abs(fp_dot[i]) + std::abs(fm_dot[i]));
                if(in_gauss){
                    g_val[i] += wg * sv;
                    g_dot[i] += wg * sd;
                }
            }
        }

        double max_err = 0.0;
        for(size_t i = 0; i < n_elems; i++){
            p.val[i] *= half;
            p.dot[i] *= half;
            p.abs_val[i] *= abs_half;
            p.abs_dot[i] *= abs_half;
            g_val[i] *= half;
            g_dot[i] *= half;
            max_err = std::max(max_err, std::abs(p.val[i] - g_val[i]));
            if(has_dual) max_err = std::max(max_err, std::abs(p.dot[i] - g_dot[i]));
        }
        p.err = max_err;
        return p;
    };

    std::vector<double> total_val, total_dot, total_abs, total_dot_abs;
    if(a == b){
        evalPoint(a, f_val, f_dot);
        total_val.assign(n_elems, 0.0);
        total_dot.assign(n_elems, 0.0);
        total_abs.assign(n_elems, 0.0);
        total_dot_abs.assign(n_elems, 0.0);
    }else{
        static constexpr size_t MAX_PANELS = 500;
        static constexpr double ABS_TOL = 1e-12;
        static constexpr double REL_TOL = 1e-10;

        Panel init = evalPanel(a, b);
        total_val = init.val;
        total_dot = init.dot;
        total_abs = init.abs_val;
        total_dot_abs = init.abs_dot;
        double total_err = init.err;

        std::vector<Panel> panels;
        panels.push_back(std::move(init));
        auto cmp = [](const Panel& x, const Panel& y) noexcept { return x.err < y.err; };

        while(panels.size() < MAX_PANELS){
            double scale = 0.0;
            for(size_t i = 0; i < n_elems; i++){
                scale = std::max(scale, std::abs(total_val[i]));
                if(has_dual) scale = std::max(scale, std::abs(total_dot[i]));
            }
            if(total_err <= std::max(ABS_TOL, REL_TOL * scale)) break;

            std::pop_heap(panels.begin(), panels.end(), cmp);
            Panel worst = std::move(panels.back());
            panels.pop_back();

            const double mid = 0.5 * (worst.lo + worst.hi);
            if(mid == worst.lo || mid == worst.hi) break;

            Panel left = evalPanel(worst.lo, mid);
            Panel right = evalPanel(mid, worst.hi);

            for(size_t i = 0; i < n_elems; i++){
                total_val[i] += left.val[i] + right.val[i] - worst.val[i];
                total_dot[i] += left.dot[i] + right.dot[i] - worst.dot[i];
                total_abs[i] += left.abs_val[i] + right.abs_val[i] - worst.abs_val[i];
                total_dot_abs[i] += left.abs_dot[i] + right.abs_dot[i] - worst.abs_dot[i];
            }
            total_err += left.err + right.err - worst.err;

            panels.push_back(std::move(left));
            std::push_heap(panels.begin(), panels.end(), cmp);
            panels.push_back(std::move(right));
            std::push_heap(panels.begin(), panels.end(), cmp);
        }

        // Snap numerical cancellation noise relative to each component's L1 integral
        for(size_t i = 0; i < n_elems; i++){
            if(std::abs(total_val[i]) <= 1e-14 * total_abs[i]) total_val[i] = 0.0;
            if(has_dual && std::abs(total_dot[i]) <= 1e-14 * total_dot_abs[i]) total_dot[i] = 0.0;
        }
    }

    // Leibniz rule contribution from differentiating variable bounds: + f(b)*b' - f(a)*a'
    if(b_is_dual && b_dot != 0.0){
        evalPoint(b, fp_val, fp_dot);
        for(size_t i = 0; i < n_elems; i++) total_dot[i] += fp_val[i] * b_dot;
    }
    if(a_is_dual && a_dot != 0.0){
        evalPoint(a, fm_val, fm_dot);
        for(size_t i = 0; i < n_elems; i++) total_dot[i] -= fm_val[i] * a_dot;
    }

    stack.resize(base);

    auto makeElem = [&](size_t i) -> ValueIndex {
        const ValueIndex v = vs.createFloat(static_cast<KiCAS2::FloatingPoint>(total_val[i]));
        if(!has_dual) return v;
        return vs.createDual(v, vs.createFloat(static_cast<KiCAS2::FloatingPoint>(total_dot[i])));
    };

    if(is_matrix){
        std::vector<ValueIndex> elems(n_elems);
        for(size_t i = 0; i < n_elems; i++) elems[i] = makeElem(i);
        stack.push_back(vs.createMatrix(mat_rows, mat_cols, std::move(elems)));
    }else{
        stack.push_back(makeElem(0));
    }
}

void VirtualMachine::derivative(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_DERIVATIVE || ast.getOp(pn) == Code::OP_PARTIAL);
    // EVENTUALLY: support reverse differentiation when preferable (dimension of differentiation variable exceeds dimension of expression)

    ParseNode expr = ast.arg<0>(pn);
    ParseNode id = ast.arg<1>(pn);
    ParseNode val_node = ast.arg<2>(pn);

    if(val_node == nullptr){
        // Pure symbolic differentiation
        const ValueIndex sym_val = vs.createSymbol(ast.getSelection(id).str());
        const size_t base = stack.size();
        pushBinding(id, sym_val);
        execute(expr);
        const ValueIndex expr_val = pop();
        stack.resize(base);
        const ValueIndex res = vs.deriveSymbolic(expr_val, sym_val);
        if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Symbolic differentiation failed");
        stack.push_back(res);
        return;
    }

    execute(val_node);
    const ValueIndex x_val = pop();
    const size_t base = stack.size();
    pushBinding(id, ValueSystem::UNKNOWN);

    if(vs.getType(x_val) == VT_Matrix){
        const size_t x_rows = vs.readMatrix(x_val).rows;
        const size_t x_cols = vs.readMatrix(x_val).cols;
        const size_t n = x_rows * x_cols;
        size_t m = 0;
        std::vector<ValueIndex> jac;

        for(size_t j = 0; j < n; j++){
            std::vector<ValueIndex> seeded = vs.readMatrix(x_val).elems;
            seeded[j] = vs.createDual(seeded[j], ValueSystem::ONE);
            writeSlot(id, vs.createMatrix(x_rows, x_cols, std::move(seeded)));
            execute(expr);
            const ValueIndex res = pop();
            const ValueIndex tan = vs.extractTangent(res);
            if(vs.getType(tan) == VT_Matrix){
                const auto& tm = vs.readMatrix(tan);
                if(j == 0){
                    m = tm.rows * tm.cols;
                    jac.assign(m * n, ValueSystem::UNKNOWN);
                }
                for(size_t i = 0; i < m; i++) jac[i * n + j] = tm.elems[i];
            }else{
                if(j == 0){
                    m = 1;
                    jac.assign(n, ValueSystem::UNKNOWN);
                }
                jac[j] = tan;
            }
        }
        stack.resize(base);
        stack.push_back(vs.createMatrix(m, n, std::move(jac)));
    }else{
        writeSlot(id, vs.createDual(x_val, ValueSystem::ONE));
        execute(expr);
        const ValueIndex res = pop();
        stack.resize(base);
        stack.push_back(vs.extractTangent(res));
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

void VirtualMachine::casesExpr(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CASES);
    const size_t nargs = ast.getNumArgs(pn);
    for(size_t i = 0; i + 1 < nargs; i += 2){
        ParseNode cond_pn = ast.arg(pn, i + 1);
        execute(cond_pn);
        const ValueIndex cond = pop();
        if(vs.isTrue(cond)){
            execute(ast.arg(pn, i));
            return;
        }
        if(!vs.isFalse(cond))
            error(ast.getSelection(cond_pn), "Conditional value condition did not evaluate to Boolean");
    }
    error(ast.getSelection(pn), "No condition satisfied in conditional value");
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
    const ParseNode lhs = ast.lhs(pn);
    if(ast.getOp(lhs) == Code::OP_SUBSCRIPT_ACCESS){
        ParseNode base = ast.arg<0>(lhs);
        if(base == nullptr || ast.getOp(base) != Code::OP_IDENTIFIER)
            error(ast.getSelection(lhs), "Subscript assignment target must be a variable");
        const ValueIndex target = readSlot(base);
        std::vector<size_t> row_indices, col_indices;
        bool scalar_result = false;
        resolveSubscriptAccess(lhs, target, row_indices, col_indices, scalar_result);
        execute(ast.rhs(pn));
        const ValueIndex rhs = pop();
        const ValueIndex updated = vs.assignMatrixSlice(target, row_indices, col_indices, rhs);
        if(updated == ValueSystem::UNKNOWN)
            error(ast.getSelection(pn), "Slice assignment dimension mismatch");
        writeSlot(base, updated);
        return;
    }

    execute(ast.rhs(pn));
    const ValueIndex val = pop();
    assert(ast.getOp(lhs) == Code::OP_IDENTIFIER);
    writeSlot(lhs, val);
}

void VirtualMachine::evalSubscriptIndices(ParseNode sub, size_t dim, std::vector<size_t>& out, bool& is_slice) {
    if(ast.getOp(sub) == Code::OP_SLICE){
        is_slice = true;
        ValueSystem::SliceSpec spec;
        const size_t nargs = ast.getNumArgs(sub);
        if(nargs >= 1 && ast.getOp(ast.arg<0>(sub)) != Code::OP_SLICE_ALL){
            execute(ast.arg<0>(sub));
            int64_t v = 0;
            if(!vs.extractInt64(pop(), v)) error(ast.getSelection(ast.arg<0>(sub)), "Slice start must be an integer");
            spec.has_start = true;
            spec.start = v;
        }
        if(nargs >= 2 && ast.getOp(ast.arg<1>(sub)) != Code::OP_SLICE_ALL){
            execute(ast.arg<1>(sub));
            int64_t v = 0;
            if(!vs.extractInt64(pop(), v)) error(ast.getSelection(ast.arg<1>(sub)), "Slice stop must be an integer");
            spec.has_stop = true;
            spec.stop = v;
        }
        if(nargs >= 3 && ast.getOp(ast.arg<2>(sub)) != Code::OP_SLICE_ALL){
            execute(ast.arg<2>(sub));
            int64_t v = 0;
            if(!vs.extractInt64(pop(), v)) error(ast.getSelection(ast.arg<2>(sub)), "Slice step must be an integer");
            spec.step = v;
        }
        if(!ValueSystem::resolveSliceIndices(dim, spec, out))
            error(ast.getSelection(sub), "Slice index out of range");
    }else{
        is_slice = false;
        execute(sub);
        int64_t idx = 0;
        if(!vs.extractInt64(pop(), idx)) error(ast.getSelection(sub), "Subscript index must be an integer");
        if(idx < 0) idx += static_cast<int64_t>(dim);
        if(idx < 0 || static_cast<size_t>(idx) >= dim)
            error(ast.getSelection(sub), "Index out of range");
        out = { static_cast<size_t>(idx) };
    }
}

void VirtualMachine::resolveSubscriptAccess(
        ParseNode pn, ValueIndex target,
        std::vector<size_t>& row_indices, std::vector<size_t>& col_indices, bool& scalar_result) {
    size_t rows = 1, cols = 1;
    if(vs.getType(target) == VT_Matrix){
        rows = vs.readMatrix(target).rows;
        cols = vs.readMatrix(target).cols;
    }else if(vs.getType(target) != VT_CasNode){
        error(ast.getSelection(pn), "Subscript access not implemented for this type");
    }

    const size_t nsubs = ast.getNumArgs(pn) - 1;
    if(nsubs == 1){
        bool is_slice = false;
        if(rows == 1){
            row_indices = { 0 };
            evalSubscriptIndices(ast.arg<1>(pn), cols, col_indices, is_slice);
        }else if(cols == 1){
            col_indices = { 0 };
            evalSubscriptIndices(ast.arg<1>(pn), rows, row_indices, is_slice);
        }else{
            error(ast.getSelection(pn), "1D subscript requires a vector or scalar");
        }
        scalar_result = !is_slice;
    }else if(nsubs == 2){
        bool r_slice = false, c_slice = false;
        evalSubscriptIndices(ast.arg<1>(pn), rows, row_indices, r_slice);
        evalSubscriptIndices(ast.arg<2>(pn), cols, col_indices, c_slice);
        scalar_result = !r_slice && !c_slice;
    }else{
        error(ast.getSelection(pn), "Matrix subscript requires 1 or 2 indices");
    }
}

void VirtualMachine::subscriptAccess(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_SUBSCRIPT_ACCESS);
    execute(ast.arg<0>(pn));
    const ValueIndex target = pop();
    std::vector<size_t> row_indices, col_indices;
    bool scalar_result = false;
    resolveSubscriptAccess(pn, target, row_indices, col_indices, scalar_result);
    const ValueIndex res = vs.sliceMatrix(target, row_indices, col_indices, scalar_result);
    if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Invalid subscript access");
    stack.push_back(res);
}

void VirtualMachine::normExpr(ParseNode pn) {
    const Code::Op op = ast.getOp(pn);
    assert(op == Code::OP_NORM || op == Code::OP_NORM_1 || op == Code::OP_NORM_INFTY || op == Code::OP_NORM_p);
    ParseNode target = (op == Code::OP_NORM_p) ? ast.lhs(pn) : ast.child(pn);
    execute(target);
    const ValueIndex tv = pop();
    ValueIndex p_val = ValueSystem::UNKNOWN;
    if(op == Code::OP_NORM_p){
        execute(ast.rhs(pn));
        p_val = pop();
    }
    const ValueIndex res = vs.normMatrix(tv, op, p_val, ast.getRationalConversionOption(pn));
    if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Runtime norm not implemented for this type");
    stack.push_back(res);
}

void VirtualMachine::rangedForStmt(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_RANGED_FOR);
    execute(ast.arg<1>(pn));
    const ValueIndex coll = pop();

    std::vector<ValueIndex> items;
    if(vs.getType(coll) == VT_Matrix){
        items = vs.readMatrix(coll).elems;
    }else{
        items.push_back(coll);
    }

    const size_t base = stack.size();
    ParseNode var_id = ast.arg<0>(pn);
    pushBinding(var_id, ValueSystem::UNKNOWN);

    for(ValueIndex elem : items){
        writeSlot(var_id, elem);
        const size_t body_base = stack.size();
        execute(ast.arg<2>(pn));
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
    }
    stack.resize(base);
}

void VirtualMachine::elementwiseAssignment(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ELEMENTWISE_ASSIGNMENT);
    ParseNode lhs = ast.lhs(pn);
    ParseNode rhs = ast.rhs(pn);
    ParseNode base_id = ast.arg<0>(lhs);
    if(base_id == nullptr || ast.getOp(base_id) != Code::OP_IDENTIFIER)
        error(ast.getSelection(lhs), "Elementwise assignment target must be a variable");

    ValueIndex target = readSlot(base_id);
    size_t rows = 1, cols = 1;
    if(vs.getType(target) == VT_Matrix){
        rows = vs.readMatrix(target).rows;
        cols = vs.readMatrix(target).cols;
    }else if(vs.getType(target) != VT_CasNode){
        error(ast.getSelection(lhs), "Elementwise assignment requires a matrix or scalar");
    }

    const size_t base_stack = stack.size();
    const size_t nsubs = ast.getNumArgs(lhs) - 1;

    if(nsubs == 1){
        ParseNode i_id = ast.arg<1>(lhs);
        pushBinding(i_id, ValueSystem::UNKNOWN);
        if(rows == 1){
            for(size_t c = 0; c < cols; c++){
                writeSlot(i_id, vs.createInt64(static_cast<int64_t>(c)));
                execute(rhs);
                const ValueIndex rhs_val = pop();
                const size_t r_idx[1] = { 0 };
                const size_t c_idx[1] = { c };
                target = vs.assignMatrixSlice(target, r_idx, c_idx, rhs_val);
                if(target == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Elementwise assignment dimension mismatch");
            }
        }else if(cols == 1){
            for(size_t r = 0; r < rows; r++){
                writeSlot(i_id, vs.createInt64(static_cast<int64_t>(r)));
                execute(rhs);
                const ValueIndex rhs_val = pop();
                const size_t r_idx[1] = { r };
                const size_t c_idx[1] = { 0 };
                target = vs.assignMatrixSlice(target, r_idx, c_idx, rhs_val);
                if(target == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Elementwise assignment dimension mismatch");
            }
        }else{
            error(ast.getSelection(lhs), "1D elementwise assignment requires a vector or scalar");
        }
    }else if(nsubs == 2){
        ParseNode s0 = ast.arg<1>(lhs);
        ParseNode s1 = ast.arg<2>(lhs);
        const bool r_var = (ast.getOp(s0) == Code::OP_IDENTIFIER);
        const bool c_var = (ast.getOp(s1) == Code::OP_IDENTIFIER);
        if(r_var) pushBinding(s0, ValueSystem::UNKNOWN);
        if(c_var) pushBinding(s1, ValueSystem::UNKNOWN);

        if(r_var && c_var){
            for(size_t r = 0; r < rows; r++){
                writeSlot(s0, vs.createInt64(static_cast<int64_t>(r)));
                for(size_t c = 0; c < cols; c++){
                    writeSlot(s1, vs.createInt64(static_cast<int64_t>(c)));
                    execute(rhs);
                    const ValueIndex rhs_val = pop();
                    const size_t r_idx[1] = { r };
                    const size_t c_idx[1] = { c };
                    target = vs.assignMatrixSlice(target, r_idx, c_idx, rhs_val);
                    if(target == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Elementwise assignment dimension mismatch");
                }
            }
        }else if(r_var && !c_var){
            std::vector<size_t> all_cols(cols);
            for(size_t c = 0; c < cols; c++) all_cols[c] = c;
            for(size_t r = 0; r < rows; r++){
                writeSlot(s0, vs.createInt64(static_cast<int64_t>(r)));
                execute(rhs);
                const ValueIndex rhs_val = pop();
                const size_t r_idx[1] = { r };
                target = vs.assignMatrixSlice(target, r_idx, all_cols, rhs_val);
                if(target == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Elementwise assignment dimension mismatch");
            }
        }else if(!r_var && c_var){
            std::vector<size_t> all_rows(rows);
            for(size_t r = 0; r < rows; r++) all_rows[r] = r;
            for(size_t c = 0; c < cols; c++){
                writeSlot(s1, vs.createInt64(static_cast<int64_t>(c)));
                execute(rhs);
                const ValueIndex rhs_val = pop();
                const size_t c_idx[1] = { c };
                target = vs.assignMatrixSlice(target, all_rows, c_idx, rhs_val);
                if(target == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Elementwise assignment dimension mismatch");
            }
        }
    }

    stack.resize(base_stack);
    writeSlot(base_id, target);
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

    const bool convert_top = (ast.getIrrationalConversionOption(pn) == IrrationalConversionOption::CONVERT_TOP_EXPRESSION);
    for(size_t i = 0; i < nargs; i++){
        execute(ast.arg(pn, i));

        ValueIndex value = pop();
        if(convert_top) value = vs.convertIrrationalToFloat(value);
        vs.writeValue(value, *str, ContextPrint);
    }

    Message msg;
    msg.type = MT_Print;
    msg.payload.str = str;
    data.msg_queue.enqueue(msg);
}

ValueIndex VirtualMachine::makeClosure(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ALGORITHM || ast.getOp(pn) == Code::OP_LAMBDA);

    std::vector<ValueIndex> val_caps;
    if(ParseNode val_list = ast.valCapList(pn)){
        const size_t nval = ast.getNumArgs(val_list);
        val_caps.reserve(nval);
        for(size_t i = 0; i < nval; i++){
            ParseNode pair = ast.arg(val_list, i);
            val_caps.push_back(readSlot(ast.rhs(pair)));
        }
    }

    std::vector<size_t> ref_cells;
    if(ParseNode ref_list = ast.refCapList(pn)){
        const size_t nref = ast.getNumArgs(ref_list);
        ref_cells.reserve(nref);
        for(size_t i = 0; i < nref; i++){
            ParseNode ref_id = ast.arg(ref_list, i);
            const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(ref_id));
            const uint32_t kind = encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
            if(kind == Code::ParseTree::SLOT_GLOBAL) continue;
            ref_cells.push_back(readCellId(ref_id));
        }
    }

    return vs.createClosure(pn, std::move(val_caps), std::move(ref_cells));
}

void VirtualMachine::algDecl(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_ALGORITHM);
    pushBinding(ast.algName(pn), makeClosure(pn));
}

void VirtualMachine::lambdaExpr(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LAMBDA);
    stack.push_back(makeClosure(pn));
}

void VirtualMachine::equalDecl(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_EQUAL);
    execute(ast.rhs(pn));
    const ValueIndex val = pop();
    pushBinding(ast.lhs(pn), val);
}

void VirtualMachine::letDecl(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_LET);
    ValueIndex val = ValueSystem::UNKNOWN;
    if(ast.arg<2>(pn) != nullptr){
        execute(ast.arg<2>(pn));
        val = pop();
    }
    pushBinding(ast.arg<0>(pn), val);
}

void VirtualMachine::call(ParseNode pn) {
    assert(ast.getOp(pn) == Code::OP_CALL);
    static constexpr size_t MAX_CALL_DEPTH = 1024;
    if(call_depth >= MAX_CALL_DEPTH)
        error(ast.getSelection(pn), "Maximum recursion depth exceeded");

    ParseNode called = ast.arg<0>(pn);
    ParseNode fn = nullptr;
    ValueIndex callee_closure = ValueSystem::UNKNOWN;

    if(called != nullptr && ast.getOp(called) == Code::OP_IDENTIFIER){
        fn = ast.getNodeRef(called);
    }
    if(fn == nullptr){
        execute(called);
        callee_closure = pop();
        const ValueType lt = vs.getType(callee_closure);
        const bool lt_s = (lt == VT_CasNode || lt == VT_Dual);
        if((lt_s || lt == VT_Matrix) &&
           ast.getNumArgs(pn) == 2 && ast.getNumPositionalArgs(pn) == 1){
            execute(ast.arg<1>(pn));
            const ValueIndex rhs = pop();
            const ValueType rt = vs.getType(rhs);
            const bool rt_s = (rt == VT_CasNode || rt == VT_Dual);
            const RationalConversionOption rat_opt = RationalConversionOption::CONVERT_ON_OVERFLOW;
            ValueIndex res = ValueSystem::UNKNOWN;
            if(lt_s && rt_s) res = vs.mulScalar(callee_closure, rhs, rat_opt);
            else if(lt == VT_Matrix && rt == VT_Matrix) res = vs.mulMatrix(callee_closure, rhs, rat_opt);
            else if(lt_s && rt == VT_Matrix) res = vs.mulScalarMatrix(callee_closure, rhs, rat_opt);
            else if(lt == VT_Matrix && rt_s) res = vs.mulScalarMatrix(rhs, callee_closure, rat_opt);
            if(res == ValueSystem::UNKNOWN) error(ast.getSelection(pn), "Runtime '*' not implemented for this type");
            stack.push_back(res);
            return;
        }
        if(vs.getType(callee_closure) != VT_Closure)
            error(ast.getSelection(pn), "Attempted to call a non-function value");
        fn = const_cast<ParseNode>(static_cast<const Code::AstNode*>(vs.readClosure(callee_closure).fn));
    }
    if(fn == nullptr || (ast.getOp(fn) != Code::OP_ALGORITHM && ast.getOp(fn) != Code::OP_LAMBDA))
        error(ast.getSelection(pn), "Unsupported callable target");

    ParseNode params = ast.paramList(fn);
    const size_t nparams = (params != nullptr) ? ast.getNumArgs(params) : 0;
    const size_t nargs = ast.getNumArgs(pn) - 1;
    const size_t npos = ast.getNumPositionalArgs(pn);

    std::vector<ValueIndex> bound(nparams, ValueSystem::UNKNOWN);
    std::vector<bool> has_bound(nparams, false);

    // Evaluate positional arguments in caller's frame
    for(size_t i = 0; i < npos; i++){
        execute(ast.arg(pn, i + 1));
        bound[i] = pop();
        has_bound[i] = true;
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
                has_bound[j] = true;
                break;
            }
        }
    }

    // Switch to callee frame & bind parameters + by-value captures
    const size_t saved_frame_base = frame_base;
    const ValueIndex saved_closure = active_closure;
    frame_base = stack.size();
    active_closure = callee_closure;

    for(size_t j = 0; j < nparams; j++){
        ParseNode param_id = ast.arg(params, j);
        if(ast.getOp(param_id) == Code::OP_EQUAL) param_id = ast.lhs(param_id);
        if(ast.getOp(param_id) == Code::OP_IN) param_id = ast.lhs(param_id);
        pushBinding(param_id, bound[j]);
    }

    if(ParseNode val_list = ast.valCapList(fn)){
        assert(callee_closure != ValueSystem::UNKNOWN);
        const auto& val_caps = vs.readClosure(callee_closure).val_caps;
        const size_t nval = ast.getNumArgs(val_list);
        for(size_t i = 0; i < nval; i++){
            ParseNode pair = ast.arg(val_list, i);
            pushBinding(ast.lhs(pair), val_caps[i]);
        }
    }

    // Evaluate default parameter expressions inside callee's capture environment
    for(size_t j = 0; j < nparams; j++){
        if(has_bound[j]) continue;
        ParseNode param = ast.arg(params, j);
        if(param == nullptr || ast.getOp(param) != Code::OP_EQUAL)
            error(ast.getSelection(pn), "Missing required argument in function call");
        execute(ast.rhs(param));
        const ValueIndex def_val = pop();
        ParseNode param_id = ast.lhs(param);
        if(ast.getOp(param_id) == Code::OP_IN) param_id = ast.lhs(param_id);
        writeSlot(param_id, def_val);
    }

    call_depth++;
    execute(ast.body(fn));
    call_depth--;

    ValueIndex ret = ValueSystem::UNKNOWN;
    if(ast.getOp(fn) == Code::OP_LAMBDA){
        ret = pop();
    }else if(flow == ControlFlow::Return){
        ret = return_value;
    }
    flow = ControlFlow::Normal;
    return_value = ValueSystem::UNKNOWN;

    stack.resize(frame_base);
    frame_base = saved_frame_base;
    active_closure = saved_closure;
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
    stack.push_back(readSlot(pn));
}

size_t VirtualMachine::allocCell(ValueIndex val) {
    const size_t cell_id = cells.size();
    cells.push_back(val);
    return cell_id;
}

void VirtualMachine::pushBinding(ParseNode lhs, ValueIndex val) {
    if(lhs != nullptr && ast.getOp(lhs) == Code::OP_IDENTIFIER){
        const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(lhs));
        const uint32_t kind = encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
        if(kind == Code::ParseTree::SLOT_LOCAL_CELL){
            stack.push_back(allocCell(val));
            return;
        }
    }
    stack.push_back(val);
}

ValueIndex VirtualMachine::readSlot(ParseNode id) const noexcept {
    const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(id));
    const uint32_t kind = encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
    const size_t idx = encoded & Code::ParseTree::SLOT_INDEX_MASK;
    switch(kind){
        case Code::ParseTree::SLOT_GLOBAL:
            assert(idx < stack.size());
            return stack[idx];
        case Code::ParseTree::SLOT_LOCAL:
            assert(frame_base + idx < stack.size());
            return stack[frame_base + idx];
        case Code::ParseTree::SLOT_LOCAL_CELL:
            assert(frame_base + idx < stack.size());
            return cells[stack[frame_base + idx]];
        case Code::ParseTree::SLOT_UPVALUE:
            assert(active_closure != ValueSystem::UNKNOWN);
            return cells[vs.readClosure(active_closure).ref_cells[idx]];
        default:
            assert(false);
            return ValueSystem::UNKNOWN;
    }
}

void VirtualMachine::writeSlot(ParseNode id, ValueIndex val) noexcept {
    const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(id));
    const uint32_t kind = encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
    const size_t idx = encoded & Code::ParseTree::SLOT_INDEX_MASK;
    switch(kind){
        case Code::ParseTree::SLOT_GLOBAL:
            assert(idx < stack.size());
            stack[idx] = val;
            return;
        case Code::ParseTree::SLOT_LOCAL:
            assert(frame_base + idx < stack.size());
            stack[frame_base + idx] = val;
            return;
        case Code::ParseTree::SLOT_LOCAL_CELL:
            assert(frame_base + idx < stack.size());
            cells[stack[frame_base + idx]] = val;
            return;
        case Code::ParseTree::SLOT_UPVALUE:
            assert(active_closure != ValueSystem::UNKNOWN);
            cells[vs.readClosure(active_closure).ref_cells[idx]] = val;
            return;
        default:
            assert(false);
    }
}

size_t VirtualMachine::readCellId(ParseNode id) const noexcept {
    const uint32_t encoded = static_cast<uint32_t>(ast.getNumArgs(id));
    const uint32_t kind = encoded & ~Code::ParseTree::SLOT_INDEX_MASK;
    const size_t idx = encoded & Code::ParseTree::SLOT_INDEX_MASK;
    if(kind == Code::ParseTree::SLOT_LOCAL_CELL){
        assert(frame_base + idx < stack.size());
        return stack[frame_base + idx];
    }
    assert(kind == Code::ParseTree::SLOT_UPVALUE && active_closure != ValueSystem::UNKNOWN);
    return vs.readClosure(active_closure).ref_cells[idx];
}

ValueIndex VirtualMachine::pop() noexcept {
    ValueIndex value = stack.back();
    stack.pop_back();
    return value;
}

}
