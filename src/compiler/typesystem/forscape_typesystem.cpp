#include "forscape_typesystem.h"

namespace Forscape {

bool TypeSystem::supportsAddOperator(TypeIndex type_index) const noexcept {
    const TypeKindMask tkm = getTypeKindMask(type_index);

    // if(tkm == TKM_Object) ... TODO: support operator overloading

    return isAddable(tkm);
}

TypeIndex TypeSystem::commonParent(TypeIndex a, TypeIndex b) noexcept {
    const TypeKindMask result_kind = lca(getTypeKindMask(a), getTypeKindMask(b));

    switch(index(result_kind)){
        case TKI_String: return STRING;
        case TKI_Scalar: return commonParent(getScalarKindMask(a), getScalarKindMask(b));
        case TKI_Object: return ERROR;  // TODO: handle operator overloading here, or polymorphism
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

        // TODO: these need the element type to be the scalar result type, and there is dimension checking
        case TKI_Matrix:
        case TKI_Numeric:

        case TKI_Function: assert(false);  // Is there cause to unify these?
        case TKI_Class: assert(false);  // Is there cause to unify these?

        default: assert(false);  // Unhandled/unreachable
    }
}

TypeIndex TypeSystem::commonParent(ScalarKindCastMask a, ScalarKindCastMask b) noexcept {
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

TypeIndex TypeSystem::list(TypeIndex child_index) {
    return unary(TKM_List, child_index);
}

TypeIndex TypeSystem::listElementType(TypeIndex list_index) const noexcept {
    assert(getTypeKindMask(list_index) == TKM_List);
    return data[list_index+1];
}

void TypeSystem::writeType(TypeIndex type_index, std::string& out) const {
    switch(getTypeKindIndex(type_index)){
        case TKI_Bool: out += "Boolean"; break;
        case TKI_Class: out += "Class"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_Function: out += "Function"; break;  // EVENTUALLY: write specific function
        case TKI_List: out += "List<"; writeType(listElementType(type_index), out); out += '>'; break;
        case TKI_Matrix: out += "Matrix"; break;  // EVENTUALLY: write element type and superscript dimensions
        case TKI_Object: out += "Object"; break;  // EVENTUALLY: write specific class - necessarily coupled with AST
        case TKI_Scalar: writeScalarKind(getScalarKindMask(type_index), out); break;
        case TKI_String: out += "String"; break;
        case TKI_TypeError: out += "Type Error"; break;
        case TKI_Unknown: out += "Unknown"; break;
        default: assert(false);
    }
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
    const TypeIndex type_index = data.size();
    data.push_back(type_kind_mask);
    data.push_back(child_type_index);

    #ifndef NDEBUG
    type_indices.insert(type_index);
    #endif

    return type_index;
}

}  // namespace Forscape
