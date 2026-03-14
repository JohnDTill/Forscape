#ifndef FORSCAPE_STMT_BLOCK_H
#define FORSCAPE_STMT_BLOCK_H

#include <ast_template.h>

namespace Forscape {

namespace Ast {

class Block : public Stmt {
private:
    std::vector<Stmt*> children;

public:
    Block(const std::vector<Stmt*>& children);
    Stmt* compile(CompilerEnv& env) override;
    virtual void interpreterExecute(ProgramData& runtime_env) override;
};

}

}

#endif  // #define FORSCAPE_STMT_BLOCK_H
