#ifndef FORSCAPE_AST_NODE_H
#define FORSCAPE_AST_NODE_H

// TODO: how do exceptions and errors fit into the framework?

#include "forscape_common.h"
#include <cassert>
#include <string>
#include <vector>

namespace Forscape {

struct ProgramData;
typedef ProgramData CompilerEnv;  // TODO: these are not the same!
class Symbol;

namespace Ast {

class Type;
class Expr;

/**
 * A `Value` is just an abstraction of any possible program data. It could be an integer,
 * a rational, a float, a string, a function, a class, or a tree representing a CAS expression.
 */
class Value {
public:
    /**
     * The `Value` is a tagged union.
     * Forscape makes the decision that the tag is the same as a Type.
     */
    virtual Type* type() const noexcept = 0;

    /**
     * All Values are convertible to string for the purposes of program output.
     */
    virtual void toString(std::string& out) const noexcept = 0;

    /**
     * Some values can be called
     */
    virtual Value* call(
        ProgramData& runtime_env,
        const std::vector<Expr*>& positional_args,
        const std::vector<std::pair<size_t, Expr*>>& named_args,
        const ParseNodePtr call_site_pn) const;

    /**
     * Some values have accessible fields
     */
    virtual Value*& access(
        ProgramData& runtime_env,
        std::string_view field_name,
        const ParseNodePtr accessor_pn);

    virtual bool isAddable() const noexcept { return false; }

    virtual double toFloat() const noexcept { assert(false); return 0; }
};

/**
 * The statement node produces a side effect.
 */
class Stmt {
public:
    /**
     * Perform static simplifications.
     */
    virtual Stmt* compile(CompilerEnv& env) = 0;

    /**
     * Produce a side effect in the runtime environment.
     */
    virtual void interpreterExecute(ProgramData& runtime_env) = 0;
};

/**
 * The expression node produces a Value. Most operations implicitly depend on the runtime environment,
 * since a subexpression may read a variable.
 */
class Expr {
public:
    /**
     * Perform static simplifications.
     */
    virtual Expr* compile(CompilerEnv& env) = 0;

    /**
     * Return the value resulting from this expression.
     */
    virtual Value* interpretValue(ProgramData& runtime_env) = 0;

    /**
     * Return a writeable location for this expression.
     */
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn);

    /**
     * Return constant value, or nullptr if non-constant.
     */
    virtual Value* constantValue() const { return nullptr; }
};

/**
 * Types define a category of Values, and are checked to ensure that operations have valid types,
 * and to dispatch the specific operation used. Types are hierarchical, with most type relationships
 * defined by a tree, except for user-defined class types which may inherit from multiple parents
 * and thus belong to a DAG.
 *
 * TODO: does multiple inheritance generally make sense? E.g. you have CAS values represented by a tree,
 * which could have a common CAS parent, but also share a parent with their respective number types e.g.
 * "real". What concept of "properties" are you reaching for? Actually, I think those are two completely
 * separate hierarchies, and you reach for one or the other depending on the operation.
 *
 * TODO: some types have additional information, even crossing into the expression tree!
 * e.g. matrices with dimensions
 *
 * It is arbitrary whether native types are lumped together with user defined types in the same
 * hierarchy, but Forscape does lump them together. The top-most Type is the `Any` type, which is
 * essentially untyped.
 */
class Type : public Expr {
public:
    /**
     * All Types must have a different parent Type, except for `Any` which returns nullptr.
     */
    virtual const Type* parentType() const noexcept = 0;

    /// Types do not reduce
    virtual Expr* compile(CompilerEnv& env) override { return this; }

    /// Types cannot show up in the interpreter
    virtual Value* interpretValue(ProgramData& runtime_env) override { assert(false); return nullptr; }

    /// Types cannot show up in the interpreter
    virtual Value*& interpretLValue(ProgramData& runtime_env, ParseNodePtr pn) override { assert(false); }
};

class Class;

struct MemberInfo {
    MemberIndex index;
    const Symbol* symbol  DEBUG_INIT_NULLPTR;
    Expr* initialiser;
    Expr* type_constraint;
    Class* defining_class  DEBUG_INIT_NULLPTR;

    MemberInfo(
            MemberIndex index,
            const Symbol& symbol,
            Expr* initialiser = nullptr,
            Expr* type_constraint = nullptr) noexcept
        : index(index),
          symbol(&symbol),
          initialiser(initialiser),
          type_constraint(type_constraint) {}

    bool isPublic() const noexcept;
};

}

}

#endif  // #define FORSCAPE_AST_NODE_H
