#ifndef FORSCAPE_VM_VALUE_H
#define FORSCAPE_VM_VALUE_H

#include <cstddef>

namespace Forscape {

union VmValue {
    size_t integer;
    double fp;
};

}  // namespace Forscape

#endif  // #ifndef FORSCAPE_VM_VALUE_H
