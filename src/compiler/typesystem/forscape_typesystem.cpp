#include "forscape_typesystem.h"

namespace Forscape {

bool TypeSystem::supportsAddOperator(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);

    // if(tkm == TKM_Object) ... TODO: support operator overloading

    return isAddable(tkm);
}

TypeIndex TypeSystem::addResultType(TypeIndex a, TypeIndex b) const noexcept {
    assert(supportsAddOperator(a));
    assert(supportsAddOperator(b));

    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_String: return STRING;
        case TKI_Scalar: return addResultType(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_TypeError: return ERROR;
        case TKI_Object: return ERROR;  // TODO: handle operator overloading here
        case TKI_Unknown: return UNKNOWN;

        // TODO: these need the element type to be the scalar result type, and there is dimension checking
        case TKI_Matrix:
        case TKI_Numeric:

        default: assert(false);  // Unhandled/unreachable
    }
}

TypeIndex TypeSystem::addResultType(ScalarKindCastMask a, ScalarKindCastMask b) noexcept {
    // EVENTUALLY: could include scalarkind as significant bits of typekind

    const ScalarKindCastMask result_kind = lca(a, b);

    switch(result_kind){
        case SKCM_Int: return INT;
        case SKCM_Rational: return RATIONAL;
        case SKCM_Real: return REAL;
        case SKCM_Float: return FLOAT;
        case SKCM_ComplexInt: return COMPLEX_INT;
        case SKCM_ComplexRational: return COMPLEX_RATIONAL;
        case SKCM_Complex: return COMPLEX;
        case SKCM_ComplexFloat: return COMPLEX_FLOAT;
        default: assert(false); return ERROR;
    }
}

void TypeSystem::writeType(TypeIndex type_index, std::string& out) const {
    switch(getTypeKindIndex(type_index)){
        case TKI_Bool: out += "Boolean"; break;
        case TKI_Class: out += "Class"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_Function: out += "Function"; break;  // EVENTUALLY: write specific function
        case TKI_List: out += "List"; break;  // EVENTUALLY: write element type
        case TKI_Matrix: out += "Matrix"; break;  // EVENTUALLY: write element type and superscript dimensions
        case TKI_Object: out += "Object"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_Scalar: writeScalarKind(getScalarKindMask(type_index), out); break;
        case TKI_String: out += "String"; break;
        case TKI_TypeError: out += "Type Error"; break;
        case TKI_Unknown: out += "Unknown"; break;
        default: assert(false);
    }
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

}  // namespace Forscape
