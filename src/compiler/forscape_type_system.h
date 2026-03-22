#ifndef FORSCAPE_TYPE_SYSTEM_H
#define FORSCAPE_TYPE_SYSTEM_H

#include "forscape_common.h"

namespace Forscape {

enum TypeKind : size_t {
    TK_UNKNOWN,
    TK_COMPLEX,
        TK_REAL,
            TK_RATIONAL,
                TK_INT,
            TK_FLOAT,
    TK_STRING,
        TK_RAW_STRING,
        TK_TYPESET_STRING,

    TK_MATRIX /* ElementType, Rows, Cols */,
};

class TypeSystem {
public:
    bool isSameType(TypeIndex a, TypeIndex b) const noexcept;
    bool isSubType(TypeIndex subtype_candidate, TypeIndex supertype_candidate) const noexcept;
    void writeType(TypeIndex type, std::string& out) const;

private:
    std::vector<size_t> data;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_TYPE_SYSTEM_H
