#include "forscape_typesystem.h"

#include "forscape_valuesystem.h"
#include <algorithm>
#include <cstring>

namespace Forscape {

TypeSystem::TypeSystem(ValueSystem& vs) noexcept : vs(vs) {}

bool TypeSystem::supportsAddOperator(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);

    // if(tkm == TKM_Object) ... EVENTUALLY: support operator overloading

    return isAddable(tkm);
}

bool TypeSystem::supportsNumericOperator(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);

    // if(tkm == TKM_Object) ... EVENTUALLY: support operator overloading

    return isNumericOperand(tkm);
}

bool TypeSystem::supportsBoolOperator(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);

    // if(tkm == TKM_Object) ... EVENTUALLY: support operator overloading

    return isBoolOperand(tkm);
}

bool TypeSystem::isInteger(TypeIndex type_index) const noexcept {
    return (getTypeKindMask(type_index) == TKM_Scalar)
           && isScalarKindStrictlyInteger(getScalarKindMask(type_index));
}

bool TypeSystem::isSymbolic(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);
    if(tkm == TKM_Scalar) return Forscape::isSymbolic(getScalarKindMask(type_index));
    return tkm == TKM_SymBool || tkm == TKM_SymMatrix;
}

TypeIndex TypeSystem::commonParent(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_Bool: return BOOLEAN;
        case TKI_Object: return ERROR;  // EVENTUALLY: handle operator overloading here, or polymorphism
        case TKI_Scalar: return commonParent(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_String: return STRING;
        case TKI_SymBool: return SYMBOLIC_BOOL;
        case TKI_Unknown: return UNKNOWN;
        case TKI_Void: return VOID;

        case TKI_List:
        case TKI_Set:
            // Don't worry about memoising types- we expect type expressions to be narrow and shallow.
            return list(commonParent(listElementType(a), listElementType(b)));

        case TKI_TypeError:
            if(noError()){
                error_msg = "cannot unify types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;

        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix: {
            const TypeIndex elem = commonParent(matEType(a), matEType(b));
            if(elem == ERROR) return ERROR;
            int64_t ra = 0, rb = 0, ca = 0, cb = 0;
            if(vs.extractInt64(matRows(a), ra) && vs.extractInt64(matRows(b), rb) && ra != rb){
                if(noError()) error_msg = "Matrix row dimension mismatch";
                return ERROR;
            }
            if(vs.extractInt64(matCols(a), ca) && vs.extractInt64(matCols(b), cb) && ca != cb){
                if(noError()) error_msg = "Matrix column dimension mismatch";
                return ERROR;
            }
            return matrix(elem, vs.unifyDims(matRows(a), matRows(b)), vs.unifyDims(matCols(a), matCols(b)), result_kind);
        }

        case TKI_Numeric: {
            if(is1x1Matrix(a) && getTypeKindIndex(b) == TKI_Scalar)
                return commonParent(matEType(a), b);
            if(is1x1Matrix(b) && getTypeKindIndex(a) == TKI_Scalar)
                return commonParent(a, matEType(b));
            if(noError()){
                error_msg = "cannot unify types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        }

        case TKI_Function: return unifyFunctions(a, b);
        case TKI_FunctionSet: return unifyFunctions(a, b);

        case TKI_Class: assert(false);  // Is there cause to unify these?

        default: assert(false); return UNKNOWN;  // Unhandled/unreachable
    }
}

TypeIndex TypeSystem::addResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_Object: return ERROR;  // EVENTUALLY: handle operator overloading here, or polymorphism
        case TKI_Scalar: return commonParent(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_String: return STRING;
        case TKI_Unknown: return UNKNOWN;

        case TKI_List:
        case TKI_Set:
            // Don't worry about memoising types- we expect type expressions to be narrow and shallow.
            return list(commonParent(listElementType(a), listElementType(b)));

        case TKI_TypeError:
            if(noError()){
                error_msg = "cannot unify types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;

        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix: {
            const TypeIndex elem = addResultType(matEType(a), matEType(b));
            if(elem == ERROR) return ERROR;
            int64_t ra = 0, rb = 0, ca = 0, cb = 0;
            const bool row_bad = vs.extractInt64(matRows(a), ra) && vs.extractInt64(matRows(b), rb) && ra != rb;
            const bool col_bad = vs.extractInt64(matCols(a), ca) && vs.extractInt64(matCols(b), cb) && ca != cb;
            if(row_bad || col_bad){
                if(noError()){
                    error_msg = "Cannot add ";
                    writeMatDims(a, error_msg);
                    error_msg += " matrix and ";
                    writeMatDims(b, error_msg);
                    error_msg += " matrix";
                }
                return ERROR;
            }
            return matrix(elem, vs.unifyDims(matRows(a), matRows(b)), vs.unifyDims(matCols(a), matCols(b)), result_kind);
        }

        case TKI_Numeric: {
            auto is1x1OrAuto = [&](TypeIndex idx) noexcept {
                if(!isMatrix(idx)) return false;
                const ValueIndex r = matRows(idx), c = matCols(idx);
                return (vs.isOne(r) || r == ValueSystem::AUTODIM) && (vs.isOne(c) || c == ValueSystem::AUTODIM);
            };
            if(is1x1OrAuto(a) && getTypeKindIndex(b) == TKI_Scalar)
                return addResultType(matEType(a), b);
            if(is1x1OrAuto(b) && getTypeKindIndex(a) == TKI_Scalar)
                return addResultType(a, matEType(b));
            if(noError()){
                error_msg = "cannot add types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        }

        case TKI_Function:
        case TKI_FunctionSet:
            if(noError()){
                error_msg = "cannot add types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;

        case TKI_Class: assert(false);  // Is there cause to unify these?

        default: assert(false); return UNKNOWN;  // Unhandled/unreachable
    }
}

TypeIndex TypeSystem::subResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix: {
            const TypeIndex elem = subResultType(matEType(a), matEType(b));
            if(elem == ERROR) return ERROR;
            int64_t ra = 0, rb = 0, ca = 0, cb = 0;
            const bool row_bad = vs.extractInt64(matRows(a), ra) && vs.extractInt64(matRows(b), rb) && ra != rb;
            const bool col_bad = vs.extractInt64(matCols(a), ca) && vs.extractInt64(matCols(b), cb) && ca != cb;
            if(row_bad || col_bad){
                if(noError()){
                    error_msg = "Cannot subtract ";
                    writeMatDims(b, error_msg);
                    error_msg += " matrix from ";
                    writeMatDims(a, error_msg);
                    error_msg += " matrix";
                }
                return ERROR;
            }
            return matrix(elem, vs.unifyDims(matRows(a), matRows(b)), vs.unifyDims(matCols(a), matCols(b)), result_kind);
        }
        case TKI_Numeric: {
            auto is1x1OrAuto = [&](TypeIndex idx) noexcept {
                if(!isMatrix(idx)) return false;
                const ValueIndex r = matRows(idx), c = matCols(idx);
                return (vs.isOne(r) || r == ValueSystem::AUTODIM) && (vs.isOne(c) || c == ValueSystem::AUTODIM);
            };
            if(is1x1OrAuto(a) && getTypeKindIndex(b) == TKI_Scalar) return subResultType(matEType(a), b);
            if(is1x1OrAuto(b) && getTypeKindIndex(a) == TKI_Scalar) return subResultType(a, matEType(b));
            if(noError()){
                error_msg = "cannot subtract types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        }
        case TKI_Scalar: return commonParent(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_Unknown: return UNKNOWN;
        case TKI_Object:
        case TKI_TypeError:
            if(noError()){
                error_msg = "cannot subtract types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        default:
            if(noError()){
                error_msg = "subtraction not yet supported for types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
    }
}

TypeIndex TypeSystem::mulResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix: {
            const TypeIndex elem = mulResultType(matEType(a), matEType(b));
            if(elem == ERROR) return ERROR;
            int64_t ca = 0, rb = 0;
            if(vs.extractInt64(matCols(a), ca) && vs.extractInt64(matRows(b), rb) && ca != rb){
                if(noError()){
                    error_msg = "Cannot multiply ";
                    writeMatDims(a, error_msg);
                    error_msg += " matrix by ";
                    writeMatDims(b, error_msg);
                    error_msg += " matrix";
                }
                return ERROR;
            }
            return matrix(elem, matRows(a), matCols(b), result_kind);
        }
        case TKI_Numeric: {
            if(isMatrix(a) && getTypeKindIndex(b) == TKI_Scalar){
                const TypeIndex elem = mulResultType(matEType(a), b);
                if(elem == ERROR) return ERROR;
                return matrix(elem, matRows(a), matCols(a), getTypeKindMask(a));
            }
            if(getTypeKindIndex(a) == TKI_Scalar && isMatrix(b)){
                const TypeIndex elem = mulResultType(a, matEType(b));
                if(elem == ERROR) return ERROR;
                return matrix(elem, matRows(b), matCols(b), getTypeKindMask(b));
            }
            if(noError()){
                error_msg = "cannot multiply types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        }
        case TKI_Scalar: return commonParent(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_Unknown: return UNKNOWN;
        case TKI_Object:
        case TKI_TypeError:
            if(noError()){
                error_msg = "cannot multiply types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        default:
            if(noError()){
                error_msg = "multiplication not yet supported for types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
    }
}

TypeIndex TypeSystem::divResultType(TypeIndex a, TypeIndex b, RationalConversionOption rat_opt) noexcept {
    if(is1x1Matrix(b)){
        b = matEType(b);
    }else if(isMatrix(b)){
        int64_t rb = 0, cb = 0;
        const bool row_not_one = vs.extractInt64(matRows(b), rb) && rb != 1;
        const bool col_not_one = vs.extractInt64(matCols(b), cb) && cb != 1;
        if(!row_not_one && !col_not_one){
            b = matEType(b);
        }else{
            if(noError()){
                error_msg = "division by matrix type \"";
                writeType(b, error_msg);
                error_msg += "\" is not supported";
            }
            return ERROR;
        }
    }

    const TypeKindMask ma = getTypeKindMask(a);
    const TypeKindMask mb = getTypeKindMask(b);

    const TypeKindMask result_kind = lca(ma, mb);
    switch(index(result_kind)){
        case TKI_Numeric:
            if(isMatrix(a) && getTypeKindIndex(b) == TKI_Scalar){
                const TypeIndex elem = divResultType(matEType(a), b, rat_opt);
                if(elem == ERROR) return ERROR;
                return matrix(elem, matRows(a), matCols(a), ma);
            }
            if(noError()){
                error_msg = "cannot divide types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        case TKI_Scalar: {
            ScalarKindCastMask base = lca(getScalarKindMask(a), getScalarKindMask(b));
            if(rat_opt == RationalConversionOption::ARBITRARY_PRECISION){
                base = static_cast<ScalarKindCastMask>(base & ~INT_BIT_MASK);
            }else if(base & RATIONAL_BIT_MASK){
                base = static_cast<ScalarKindCastMask>(
                    base & ~(INT_BIT_MASK | RATIONAL_BIT_MASK | EXACT_BIT_MASK));
            }
            return typeFromScalarKind(base);
        }
        case TKI_Unknown: return UNKNOWN;
        case TKI_Object:
        case TKI_TypeError:
            if(noError()){
                error_msg = "cannot divide types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
        default:
            if(noError()){
                error_msg = "division not yet supported for types \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
    }
}

void TypeSystem::writeMatDims(TypeIndex mat_index, std::string& out) const {
    ValueIndex r = matRows(mat_index);
    ValueIndex c = matCols(mat_index);
    if(vs.getType(r) == VT_DefaultDim) r = vs.dimDefaultValue(r);
    if(vs.getType(c) == VT_DefaultDim) c = vs.dimDefaultValue(c);
    vs.writeValue(r, out);
    out += "×";
    vs.writeValue(c, out);
}

bool TypeSystem::is1x1Matrix(TypeIndex index) const noexcept {
    return isMatrix(index) && vs.isOne(matRows(index)) && vs.isOne(matCols(index));
}

TypeIndex TypeSystem::transposeResultType(TypeIndex a) noexcept {
    if(isMatrix(a)) return matrix(matEType(a), matCols(a), matRows(a), getTypeKindMask(a));
    if(getTypeKindIndex(a) == TKI_Scalar || getTypeKindIndex(a) == TKI_Unknown) return a;
    if(noError()){
        error_msg = "Transpose not supported for type \"";
        writeType(a, error_msg);
        error_msg += '"';
    }
    return ERROR;
}

TypeIndex TypeSystem::pseudoInverseResultType(TypeIndex a) noexcept {
    if(isMatrix(a)) return matrix(FLOAT, matCols(a), matRows(a), TKM_DenseMatrix);
    if(getTypeKindIndex(a) == TKI_Scalar) return FLOAT;
    if(getTypeKindIndex(a) == TKI_Unknown) return UNKNOWN;
    if(noError()){
        error_msg = "Pseudoinverse not supported for type \"";
        writeType(a, error_msg);
        error_msg += '"';
    }
    return ERROR;
}

TypeIndex TypeSystem::dotResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindIndex ka = getTypeKindIndex(a);
    const TypeKindIndex kb = getTypeKindIndex(b);
    if(ka == TKI_Unknown || kb == TKI_Unknown) return UNKNOWN;
    if(ka == TKI_Scalar && kb == TKI_Scalar) return mulResultType(a, b);
    if(isMatrix(a) && isMatrix(b)){
        int64_t ra = 0, ca = 0, rb = 0, cb = 0;
        if(vs.extractInt64(matRows(a), ra) && vs.extractInt64(matCols(a), ca) &&
           vs.extractInt64(matRows(b), rb) && vs.extractInt64(matCols(b), cb) &&
           (ra * ca != rb * cb)){
            if(noError()){
                error_msg = "Cannot take dot product of ";
                writeMatDims(a, error_msg);
                error_msg += " and ";
                writeMatDims(b, error_msg);
                error_msg += " matrices";
            }
            return ERROR;
        }
        return mulResultType(matEType(a), matEType(b));
    }
    if(noError()){
        error_msg = "Dot product not supported for types \"";
        writeType(a, error_msg);
        error_msg += "\" and \"";
        writeType(b, error_msg);
        error_msg += '"';
    }
    return ERROR;
}

TypeIndex TypeSystem::crossResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindIndex ka = getTypeKindIndex(a);
    const TypeKindIndex kb = getTypeKindIndex(b);
    if(ka == TKI_Unknown || kb == TKI_Unknown) return UNKNOWN;
    if(isMatrix(a) && isMatrix(b)){
        int64_t ra = 0, ca = 0, rb = 0, cb = 0;
        const bool a_bad = vs.extractInt64(matRows(a), ra) && vs.extractInt64(matCols(a), ca) && ra * ca != 3;
        const bool b_bad = vs.extractInt64(matRows(b), rb) && vs.extractInt64(matCols(b), cb) && rb * cb != 3;
        if(a_bad || b_bad){
            if(noError()){
                error_msg = "Cross product requires 3D vectors, found ";
                writeMatDims(a, error_msg);
                error_msg += " and ";
                writeMatDims(b, error_msg);
                error_msg += " matrices";
            }
            return ERROR;
        }
        const TypeIndex elem = mulResultType(matEType(a), matEType(b));
        if(elem == ERROR) return ERROR;
        return matrix(elem, matRows(a), matCols(a), lca(getTypeKindMask(a), getTypeKindMask(b)));
    }
    if(noError()){
        error_msg = "Cross product not supported for types \"";
        writeType(a, error_msg);
        error_msg += "\" and \"";
        writeType(b, error_msg);
        error_msg += '"';
    }
    return ERROR;
}

TypeIndex TypeSystem::boolResultType(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_Bool: return BOOLEAN;
        case TKI_SymBool: return SYMBOLIC_BOOL;
        case TKI_Unknown: return UNKNOWN;
        default:
            if(noError()){
                error_msg = "Boolean operator requires Boolean operands, not \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
    }
}

static bool unaryMathCanProduceComplex(Code::Op op) noexcept {
    switch(op){
        case Code::OP_ARCCOSECANT: return true;
        case Code::OP_ARCCOSINE: return true;
        case Code::OP_ARCSECANT: return true;
        case Code::OP_ARCSINE: return true;
        case Code::OP_HYPERBOLIC_ARCCOSINE: return true;
        case Code::OP_HYPERBOLIC_ARCCOTANGENT: return true;
        case Code::OP_HYPERBOLIC_ARCSECANT: return true;
        case Code::OP_HYPERBOLIC_ARCTANGENT: return true;
        case Code::OP_LOGARITHM: return true;
        case Code::OP_NATURAL_LOG: return true;
        case Code::OP_SQRT: return true;
        default: return false;
    }
}

TypeIndex TypeSystem::unaryMathResultType(Code::Op op, TypeIndex a, ComplexSupportOption complex_opt) noexcept {
    const TypeKindIndex kind = getTypeKindIndex(a);
    if(kind == TKI_Unknown) return UNKNOWN;
    if(isMatrix(a) && (op == Code::OP_ABS || op == Code::OP_EXP)){
        int64_t r = 0, c = 0;
        if(vs.extractInt64(matRows(a), r) && vs.extractInt64(matCols(a), c) && r != c){
            if(noError()){
                error_msg = (op == Code::OP_ABS) ? "Determinant requires a square matrix, not "
                                                 : "Matrix exponential requires a square matrix, not ";
                writeMatDims(a, error_msg);
                error_msg += " matrix";
            }
            return ERROR;
        }
        return (op == Code::OP_ABS) ? matEType(a) : matrix(FLOAT, matRows(a), matCols(a), TKM_DenseMatrix);
    }
    if(kind != TKI_Scalar){
        if(noError()){
            error_msg = "Math function requires scalar operand, not \"";
            writeType(a, error_msg);
            error_msg += '"';
        }
        return ERROR;
    }

    const ScalarKindCastMask mask = getScalarKindMask(a);
    switch(op){
        case Code::OP_ABS: return typeFromScalarKind(static_cast<ScalarKindCastMask>(mask | NOT_COMPLEX_BIT_MASK));
        case Code::OP_CEIL: return isSymbolic(mask) ? SYM_INT : INT;
        case Code::OP_FACTORIAL: return isSymbolic(mask) ? SYM_INT : INT;
        case Code::OP_FLOOR: return isSymbolic(mask) ? SYM_INT : INT;
        case Code::OP_SIGN_FUNCTION: return isSymbolic(mask) ? SYM_INT : INT;
        default: {
            ScalarKindInt result_mask = mask & ~(INT_BIT_MASK | RATIONAL_BIT_MASK);
            if(complex_opt == ComplexSupportOption::ENABLED && unaryMathCanProduceComplex(op))
                result_mask &= ~NOT_COMPLEX_BIT_MASK;
            return typeFromScalarKind(static_cast<ScalarKindCastMask>(result_mask));
        }
    }
}

TypeIndex TypeSystem::binaryMathResultType(
        Code::Op op, TypeIndex a, TypeIndex b,
        ComplexSupportOption complex_opt,
        RationalConversionOption rat_opt,
        bool rhs_is_nonneg_int) noexcept {
    if(op == Code::OP_POWER && getTypeKindIndex(a) == TKI_Scalar && isMatrix(b)){
        int64_t r = 0, c = 0;
        if(vs.extractInt64(matRows(b), r) && vs.extractInt64(matCols(b), c) && r != c){
            if(noError()){
                error_msg = "Matrix exponential requires a square matrix, not ";
                writeMatDims(b, error_msg);
                error_msg += " matrix";
            }
            return ERROR;
        }
        return matrix(FLOAT, matRows(b), matCols(b), TKM_DenseMatrix);
    }
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));
    switch(index(result_kind)){
        case TKI_Unknown: return UNKNOWN;
        case TKI_Scalar: {
            const ScalarKindCastMask ma = getScalarKindMask(a);
            const ScalarKindCastMask mb = getScalarKindMask(b);
            const ScalarKindCastMask base = lca(ma, mb);
            switch(op){
                case Code::OP_BINOMIAL:
                    return isSymbolic(base) ? SYM_INT : INT;
                case Code::OP_MODULUS:
                    return typeFromScalarKind(base);
                case Code::OP_POWER: {
                    if(mb & INT_BIT_MASK){
                        if((ma & INT_BIT_MASK) && rhs_is_nonneg_int)
                            return typeFromScalarKind(base);
                        if(ma & RATIONAL_BIT_MASK){
                            if(rat_opt == RationalConversionOption::CONVERT_TO_FLOAT)
                                return typeFromScalarKind(static_cast<ScalarKindCastMask>(
                                    base & ~(INT_BIT_MASK | RATIONAL_BIT_MASK | EXACT_BIT_MASK)));
                            return typeFromScalarKind(static_cast<ScalarKindCastMask>(base & ~INT_BIT_MASK));
                        }
                        return typeFromScalarKind(static_cast<ScalarKindCastMask>(
                            base & ~(INT_BIT_MASK | RATIONAL_BIT_MASK)));
                    }
                    ScalarKindInt result_mask = base & ~(INT_BIT_MASK | RATIONAL_BIT_MASK);
                    if(complex_opt == ComplexSupportOption::ENABLED)
                        result_mask &= ~NOT_COMPLEX_BIT_MASK;
                    return typeFromScalarKind(static_cast<ScalarKindCastMask>(result_mask));
                }
                default: {
                    ScalarKindInt result_mask = base & ~(INT_BIT_MASK | RATIONAL_BIT_MASK);
                    if(complex_opt == ComplexSupportOption::ENABLED &&
                       (op == Code::OP_ROOT || op == Code::OP_LOGARITHM_BASE))
                        result_mask &= ~NOT_COMPLEX_BIT_MASK;
                    return typeFromScalarKind(static_cast<ScalarKindCastMask>(result_mask));
                }
            }
        }
        default:
            if(noError()){
                error_msg = "Math function requires scalar operands, not \"";
                writeType(a, error_msg);
                error_msg += "\" and \"";
                writeType(b, error_msg);
                error_msg += '"';
            }
            return ERROR;
    }
}

constexpr TypeIndex TypeSystem::typeFromScalarKind(ScalarKindCastMask a) noexcept {
    switch(a){
        case SKCM_Int: return INT;
        case SKCM_Rational: return RATIONAL;
        case SKCM_Real: return REAL;
        case SKCM_Float: return FLOAT;
        case SKCM_ComplexInt: return COMPLEX_INT;
        case SKCM_ComplexRational: return COMPLEX_RATIONAL;
        case SKCM_Complex: return COMPLEX;
        case SKCM_ComplexFloat: return COMPLEX_FLOAT;

        case SKCM_SymInt: return SYM_INT;
        case SKCM_SymRational: return SYM_RATIONAL;
        case SKCM_SymReal: return SYM_REAL;
        case SKCM_SymFloat: return SYM_FLOAT;
        case SKCM_SymComplexInt: return SYM_COMPLEX_INT;
        case SKCM_SymComplexRational: return SYM_COMPLEX_RATIONAL;
        case SKCM_SymComplex: return SYM_COMPLEX;
        case SKCM_SymComplexFloat: return SYM_COMPLEX_FLOAT;

        default: assert(false); return ERROR;
    }
}

constexpr TypeIndex TypeSystem::commonParent(ScalarKindCastMask a, ScalarKindCastMask b) noexcept {
    // EVENTUALLY: could include scalarkind as significant bits of typekind

    const ScalarKindCastMask result_kind = lca(a, b);
    return typeFromScalarKind(result_kind);
}

bool TypeSystem::isSubtype(TypeIndex sub_candidate, TypeIndex sup_candidate) noexcept {
    // EVENTUALLY: this should be a const method, but the current implementation could spuriously create nodes

    if(sub_candidate == UNKNOWN) return true;
    if(isMatrix(sub_candidate) && matEType(sub_candidate) == UNKNOWN && isMatrix(sup_candidate)) return true;
    const TypeIndex parent = commonParent(sub_candidate, sup_candidate);
    return parent != ERROR && isEqual(parent, sup_candidate);
}

bool TypeSystem::isEqual(TypeIndex a, TypeIndex b) const noexcept {
    if(a == b) return true;

    const TypeKindMask ma = getTypeKindMask(a);
    const TypeKindMask mb = getTypeKindMask(b);
    if(ma != mb) return false;

    switch(ma){
        case TKM_Bool: return true;
        case TKM_SymBool: return true;
        case TKM_DenseMatrix: return isEqualMatrix(a, b);
        case TKM_Scalar: return getScalarKindMask(a) == getScalarKindMask(b);
        case TKM_SparseMatrix: return isEqualMatrix(a, b);
        case TKM_String: return true;
        case TKM_SymMatrix: return isEqualMatrix(a, b);
        case TKM_Unknown: assert(a == UNKNOWN); assert(b == UNKNOWN); return true;
        case TKM_Function: return a == b;
        case TKM_FunctionSet: {
            const size_t n = getFunctionSetSize(a);
            if(n != getFunctionSetSize(b)) return false;
            for(size_t i = 0; i < n; i++){
                if(getFunctionSetElement(a, i) != getFunctionSetElement(b, i)) return false;
            }
            return true;
        }
        case TKM_List: return isEqual(listElementType(a), listElementType(b));
        case TKM_Class:
        case TKM_Object:
        case TKM_Module: return data[a+1] == data[b+1];
        case TKM_Void:
        case TKM_TypeError: return true;
        default: assert(false); return false;
    }
}

bool TypeSystem::isEqualMatrix(TypeIndex a, TypeIndex b) const noexcept {
    return isEqual(matEType(a), matEType(b))
        && vs.isEqual(matRows(a), matRows(b))
        && vs.isEqual(matCols(a), matCols(b));
}

size_t TypeSystem::hash(TypeIndex a) const noexcept {
    const TypeKindMask ma = getTypeKindMask(a);
    switch(ma){
        case TKM_Bool: return 1397843892702uLL;
        case TKM_SymBool: return 7253632655uLL;
        case TKM_DenseMatrix: return 123783127u ^ hashMatrix(a);
        case TKM_Scalar: return getScalarKindMask(a);
        case TKM_SparseMatrix: return 756136146u ^ hashMatrix(a);
        case TKM_String: return 857146721714uLL;
        case TKM_SymMatrix: return 9874379243873u ^ hashMatrix(a);
        case TKM_Unknown: assert(a == UNKNOWN); return 998437368752uLL;
        case TKM_Function: return 0x9e3779b97f4a7c15uLL ^ static_cast<size_t>(a);
        case TKM_FunctionSet: {
            const size_t n = getFunctionSetSize(a);
            size_t h = 0x5bf03635uLL ^ n;
            for(size_t i = 0; i < n; i++)
                h ^= (h << 5) ^ (h >> 2) ^ static_cast<size_t>(getFunctionSetElement(a, i));
            return h;
        }
        case TKM_List: return 0x517cc1b727220a95uLL ^ hash(listElementType(a));
        case TKM_Class:
        case TKM_Object:
        case TKM_Module: return static_cast<size_t>(ma) ^ (static_cast<size_t>(data[a+1]) << 8u);
        case TKM_Void: return 0x243f6a8885a308d3uLL;
        case TKM_TypeError: return 0x13198a2e03707344uLL;
        default: assert(false); return 0;
    }
}

size_t TypeSystem::hashMatrix(TypeIndex a) const noexcept {
    return hash(matEType(a)) ^ (vs.hash(matRows(a)) << 4u) ^ (vs.hash(matCols(a)) << 12u);
}

TypeIndex TypeSystem::wrapComplex(TypeIndex index) {
    const TypeKindIndex tki = getTypeKindIndex(index);
    switch(tki){
        case TKI_DenseMatrix: return matrix(wrapComplex(matEType(index)), matRows(index), matCols(index));
        case TKI_Scalar: return typeFromScalarKind(complex(getScalarKindMask(index)));
        case TKI_SymMatrix: return matrix(wrapComplex(matEType(index)), matRows(index), matCols(index), TKM_SymMatrix);
        case TKI_Unknown: return UNKNOWN;
        default: assert(false); return UNKNOWN;
    }
}

TypeIndex TypeSystem::wrapSymbolic(TypeIndex index) {
    const TypeKindIndex tki = getTypeKindIndex(index);
    switch(tki){
        case TKI_Bool: return SYMBOLIC_BOOL;
        case TKI_DenseMatrix: return matrix(matEType(index), matRows(index), matCols(index), TKM_SymMatrix);
        case TKI_Scalar: return typeFromScalarKind(symbolic(getScalarKindMask(index)));
        case TKI_Unknown: return UNKNOWN;
        default: assert(false); return UNKNOWN;
    }
}

TypeIndex TypeSystem::matrix(TypeIndex element_type, ValueIndex rows, ValueIndex cols, TypeKindMask tkm) {
    const TypeIndex type_index = static_cast<TypeIndex>(data.size());
    #ifndef NDEBUG
    type_indices.insert(type_index);
    #endif

    data.push_back(tkm);
    data.push_back(element_type);
    data.push_back(static_cast<uint32_t>(rows));
    data.push_back(static_cast<uint32_t>(cols));

    return type_index;
}

bool TypeSystem::isMatrix(TypeIndex index) const noexcept {
    return getTypeKindMask(index) & MATRIX_BIT_MASK;
}

TypeIndex TypeSystem::matEType(TypeIndex mat_index) const noexcept {
    assert(isMatrix(mat_index));
    return data[mat_index + 1];
}

void TypeSystem::setMatRows(TypeIndex mat_index, ValueIndex rows) noexcept {
    assert(isMatrix(mat_index));
    data[mat_index + 2] = static_cast<uint32_t>(rows);
}

ValueIndex TypeSystem::matRows(TypeIndex mat_index) const noexcept {
    assert(isMatrix(mat_index));
    return data[mat_index + 2];
}

void TypeSystem::setMatCols(TypeIndex mat_index, ValueIndex cols) noexcept {
    assert(isMatrix(mat_index));
    data[mat_index + 3] = static_cast<uint32_t>(cols);
}

ValueIndex TypeSystem::matCols(TypeIndex mat_index) const noexcept {
    assert(isMatrix(mat_index));
    return data[mat_index + 3];
}

TypeIndex TypeSystem::blockEType(TypeIndex index) const noexcept {
    switch (getTypeKindIndex(index)) {
        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix:
            return matEType(index);

        default: return index;
    }
}

TypeIndex TypeSystem::blockRows(TypeIndex index) const noexcept {
    switch (getTypeKindIndex(index)) {
        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix:
            return static_cast<TypeIndex>(matRows(index));

        default: return static_cast<TypeIndex>(ValueSystem::ONE);
    }
}

TypeIndex TypeSystem::blockCols(TypeIndex index) const noexcept {
    switch (getTypeKindIndex(index)) {
        case TKI_DenseMatrix:
        case TKI_SparseMatrix:
        case TKI_SymMatrix:
            return static_cast<TypeIndex>(matCols(index));

        default: return static_cast<TypeIndex>(ValueSystem::ONE);
    }
}

TypeIndex TypeSystem::list(TypeIndex child_index) {
    return unary(TKM_List, child_index);
}

TypeIndex TypeSystem::listElementType(TypeIndex list_index) const noexcept {
    assert(getTypeKindMask(list_index) == TKM_List);
    return data[list_index+1];
}

bool TypeSystem::isClass(TypeIndex index) const noexcept {
    return getTypeKindMask(index) == TKM_Class;
}

TypeIndex TypeSystem::createClass(size_t class_ptr) {
    assert(class_ptr <= std::numeric_limits<TypeIndex>::max());

    return unary(TKM_Class, static_cast<TypeIndex>(class_ptr));
}

size_t TypeSystem::getClassPtr(TypeIndex class_index) const noexcept {
    assert(class_index <= std::numeric_limits<TypeIndex>::max());
    return data[class_index+1];
}

TypeIndex TypeSystem::createObject(TypeIndex class_index) {
    assert(getTypeKindMask(class_index) == TKM_Class);

    return unary(TKM_Object, class_index);
}

TypeIndex TypeSystem::getObjectClass(TypeIndex obj_index) const noexcept {
    assert(getTypeKindMask(obj_index) == TKM_Object);

    return data[obj_index+1];
}

TypeIndex TypeSystem::getObjectClassPtr(TypeIndex obj_index) const noexcept {
    return static_cast<TypeIndex>(getClassPtr(getObjectClass(obj_index)));
}

namespace {
constexpr size_t FN_PTR_WORDS = (sizeof(ParseNode) + sizeof(uint32_t) - 1) / sizeof(uint32_t);
constexpr size_t FN_RET_OFFSET = 1 + FN_PTR_WORDS;
constexpr size_t FN_NREF_OFFSET = FN_RET_OFFSET + 1;
constexpr size_t FN_REF_OFFSET = FN_NREF_OFFSET + 1;
}

TypeIndex TypeSystem::createFunction(ParseNode fn_ptr, size_t num_val_cap, size_t num_ref_cap) {
    data.insert(data.end(), num_val_cap, UNKNOWN);
    data.push_back(static_cast<uint32_t>(num_val_cap));
    const TypeIndex index = static_cast<TypeIndex>(data.size());
    #ifndef NDEBUG
    type_indices.insert(index);
    #endif
    data.push_back(TKM_Function);
    const size_t ptr_pos = data.size();
    data.resize(ptr_pos + FN_PTR_WORDS);
    std::memcpy(data.data() + ptr_pos, &fn_ptr, sizeof(ParseNode));
    data.push_back(INVALID);  // return type
    data.push_back(static_cast<uint32_t>(num_ref_cap));
    data.insert(data.end(), num_ref_cap, UNKNOWN);
    return index;
}

TypeIndex TypeSystem::createFunctionSet(const std::vector<TypeIndex>& fns) {
    assert(fns.size() >= 2);
    const TypeIndex index = static_cast<TypeIndex>(data.size());
    #ifndef NDEBUG
    type_indices.insert(index);
    #endif
    data.push_back(TKM_FunctionSet);
    data.push_back(static_cast<uint32_t>(fns.size()));
    data.insert(data.end(), fns.begin(), fns.end());
    return index;
}

size_t TypeSystem::getFunctionSetSize(TypeIndex fn_set) const noexcept {
    assert(getTypeKindMask(fn_set) == TKM_FunctionSet);
    return data[fn_set + 1];
}

TypeIndex TypeSystem::getFunctionSetElement(TypeIndex fn_set, size_t index) const noexcept {
    assert(index < getFunctionSetSize(fn_set));
    return data[fn_set + 2 + index];
}

TypeIndex TypeSystem::unifyFunctions(TypeIndex a, TypeIndex b) {
    if(a == b) return a;

    std::vector<TypeIndex> merged;
    auto append = [&](TypeIndex t) {
        if(getTypeKindIndex(t) == TKI_FunctionSet){
            const size_t n = getFunctionSetSize(t);
            for(size_t i = 0; i < n; i++) merged.push_back(getFunctionSetElement(t, i));
        }else{
            assert(getTypeKindIndex(t) == TKI_Function);
            merged.push_back(t);
        }
    };
    append(a);
    append(b);
    std::sort(merged.begin(), merged.end());
    merged.erase(std::unique(merged.begin(), merged.end()), merged.end());

    if(merged.size() == 1) return merged[0];
    if(getTypeKindIndex(a) == TKI_FunctionSet && merged.size() == getFunctionSetSize(a)) return a;
    if(getTypeKindIndex(b) == TKI_FunctionSet && merged.size() == getFunctionSetSize(b)) return b;
    return createFunctionSet(merged);
}

ParseNode TypeSystem::getFuncNode(TypeIndex function_index) const noexcept {
    assert(getTypeKindMask(function_index) == TKM_Function);

    ParseNode fn_ptr = nullptr;
    std::memcpy(&fn_ptr, data.data() + function_index + 1, sizeof(ParseNode));
    return fn_ptr;
}

void TypeSystem::setReturnType(TypeIndex function_index, TypeIndex ret_type) noexcept {
    assert(getTypeKindMask(function_index) == TKM_Function);
    data[function_index + FN_RET_OFFSET] = ret_type;
}

TypeIndex TypeSystem::getReturnType(TypeIndex function_index) const noexcept {
    assert(getTypeKindMask(function_index) == TKM_Function);
    return data[function_index + FN_RET_OFFSET];
}

TypeIndex TypeSystem::getNumValCap(TypeIndex function_index) const noexcept {
    assert(getTypeKindMask(function_index) == TKM_Function);
    return data[function_index-1];
}

TypeIndex TypeSystem::getNumRefCap(TypeIndex function_index) const noexcept {
    assert(getTypeKindMask(function_index) == TKM_Function);
    return data[function_index + FN_NREF_OFFSET];
}

TypeIndex TypeSystem::getRefCapType(TypeIndex function_index, size_t index) const noexcept {
    assert(index < getNumRefCap(function_index));
    return data[function_index + FN_REF_OFFSET + index];
}

void TypeSystem::setRefCapType(TypeIndex function_index, size_t index, TypeIndex ref_cap_type) noexcept {
    assert(index < getNumRefCap(function_index));
    data[function_index + FN_REF_OFFSET + index] = ref_cap_type;
}

TypeIndex TypeSystem::getValCapType(TypeIndex function_index, size_t index) const noexcept {
    assert(index < getNumValCap(function_index));
    return data[function_index-2-index];
}

void TypeSystem::setValCapType(TypeIndex function_index, size_t index, TypeIndex val_cap_type) noexcept {
    assert(index < getNumValCap(function_index));
    data[function_index-2-index] = val_cap_type;
}

void TypeSystem::writeType(TypeIndex type_index, std::string& out) const {
    switch(getTypeKindIndex(type_index)){
        case TKI_Bool: out += "Boolean"; break;
        case TKI_Class: out += "Class"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_DenseMatrix: writeMatrix(type_index, out); break;
        case TKI_List: out += "List<"; writeType(listElementType(type_index), out); out += '>'; break;
        case TKI_Module: out += "Module"; break;
        case TKI_Object: out += "Object"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_Scalar: writeScalarKind(getScalarKindMask(type_index), out); break;
        case TKI_SparseMatrix: out += "Sparse<"; writeMatrix(type_index, out); out += '>'; break;
        case TKI_String: out += "String"; break;
        case TKI_SymBool: out += "Sym<Boolean>"; break;
        case TKI_SymMatrix: out += "Sym<"; writeMatrix(type_index, out); out += '>'; break;
        case TKI_TypeError: out += "Type Error"; break;
        case TKI_Unknown: out += "Unknown"; break;
        case TKI_Function: writeFunction(type_index, out); break;
        case TKI_FunctionSet: out += "Function"; break;
        case TKI_Void: out += "void"; break;

        default: assert(false);
    }
}

#ifndef NDEBUG
std::string TypeSystem::toString(TypeIndex type_index) const {
    std::string out;
    writeType(type_index, out);
    return out;
}
#endif

void TypeSystem::writeMatrix(TypeIndex type_index, std::string& out) const {
    assert(getTypeKindMask(type_index) & MATRIX_BIT_MASK);
    writeType(matEType(type_index), out);
    out += "⁜^⏴";
    vs.writeValue(matRows(type_index), out);
    out += "×";
    vs.writeValue(matCols(type_index), out);
    out += "⏵";
}

bool TypeSystem::noError() const noexcept {
    return error_msg.empty();
}

const std::string& TypeSystem::errorMessage() const noexcept {
    return error_msg;
}

void TypeSystem::resetError() noexcept {
    error_msg.clear();
}

TypeKindMask TypeSystem::getTypeKindMask(TypeIndex type_index) const noexcept {
    assert(isValidIndex(type_index));

    return static_cast<TypeKindMask>(data[type_index]);
}

TypeKindIndex TypeSystem::getTypeKindIndex(TypeIndex type_index) const noexcept {
    return index(getTypeKindMask(type_index));
}

ScalarKindCastMask TypeSystem::getScalarKindMask(TypeIndex type_index) const noexcept {
    assert(getTypeKindMask(type_index) == TKM_Scalar);
    return static_cast<ScalarKindCastMask>(data[type_index+1]);
}

TypeIndex TypeSystem::unary(TypeKindMask type_kind_mask, TypeIndex child_type_index) {
    const TypeIndex type_index = static_cast<TypeIndex>(data.size());
    data.push_back(type_kind_mask);
    data.push_back(child_type_index);

    #ifndef NDEBUG
    type_indices.insert(type_index);
    #endif

    return type_index;
}

void TypeSystem::writeFunction(TypeIndex, std::string& out) const {
    out += "Function";  // EVENTUALLY: printing functions is not really working
    return;

    // const size_t nparams = functionNumParams(fn_index);
    // if(nparams){
    //     writeType(getFunctionParam(fn_index, 0), out);
    //     for(size_t i = 1; i < nparams; i++){
    //         out += "×";
    //         writeType(getFunctionParam(fn_index, i), out);
    //     }
    // }else{
    //     out += "Void";
    // }
    // out += " ↦ ";
    // writeType(getFunctionRetType(fn_index), out);
}

}  // namespace Forscape
