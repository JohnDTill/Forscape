#ifndef FORSCAPE_VALUE_ALGORITHM_H
#define FORSCAPE_VALUE_ALGORITHM_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Algorithm : public Value {
public:
    Stmt* body;
    std::vector<Expr*> parameters;
    std::vector<Expr*> referenceCaptures;
    std::vector<Expr*> valueCaptures;

    Algorithm(
        Stmt* body,
        const std::vector<Expr*>& parameters,
        const std::vector<Expr*>& referenceCaptures,
        const std::vector<Expr*>& valueCaptures);

    virtual Type* type() const noexcept override;
    virtual void toString(std::string& out) const noexcept override;
};

}

}

#endif  // #define FORSCAPE_VALUE_ALGORITHM_H
