#ifndef FORSCAPE_AST_NODE_H
#define FORSCAPE_AST_NODE_H

// TODO: how do exceptions and errors fit into the framework?

#include "forscape_common.h"
#include <cassert>
#include <string>
#include <vector>

namespace Forscape {

struct ProgramData;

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
    virtual Value* call(const std::vector<Expr*>& args) const {
        // DO THIS: default is not callable
    }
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
class Type {
public:
    /**
     * All Types must have a different parent Type, except for `Any` which returns nullptr.
     */
    virtual const Type* parentType() const noexcept = 0;

    bool isSubtype(const Type* candidate_parent) const noexcept;

    static const Type* getLeastCommonAncestor(const Type* A, const Type* B) noexcept;

    static const Type* getLeastCommonAncestor(std::vector<const Type*>& types) {
        assert(!types.empty());
        if(types.size() == 1) return types.front();
        const Type* lca = getLeastCommonAncestor(types[0], types[1]);
        for(std::size_t i = 2; i < types.size(); i++)
            lca = getLeastCommonAncestor(lca, types[i]);

        return lca;
    }

    // TODO: What about constraints?
    // std::vector<Expr*> constraints;
};

/**
 * The `AstNode` generalises everything belonging to the AST, including statements and expressions.
 */
class AstNode {
public:
    std::vector<AstNode*> children;

    /**
     * Do any simplifications possible with the available compile time data.
     * Return `this` if no simplification is possible.
     */
    virtual AstNode* compile() = 0;
};

/**
 * The statement node produces a side effect.
 */
class Stmt : public AstNode {
public:
    /**
     * Produce a side effect in the runtime environment.
     */
    virtual void execute(ProgramData& runtime_env) = 0;
};

/**
 * The expression node produces a Value. Most operations implicitly depend on the runtime environment,
 * since a subexpression may read a variable.
 */
class Expr : public AstNode {
public:
    /**
     * Return the value resulting from this expression.
     */
    virtual const Value* evaluate(ProgramData& runtime_env) = 0;

    /**
     * Return a writeable location for this expression.
     */
    virtual size_t getLValue(ProgramData& runtime_env) { return NONE; }

    /**
     * Get the broadest type the value is allowed to be.
     */
    virtual const Type* getTypeConstraint(const ProgramData& runtime_env) = 0;
};

class EnumType {

};

class EnumValue {

};

class ClassType {

};

class ClassValue {

};

class DictionaryType {

};

class DictionaryValue {

};

class SymbolInstance {
public:
    SymbolInstance* last_instance = nullptr;
    Type* type_constraint;
    Type* type_observed_lca;
};

}

}

#endif  // #define FORSCAPE_AST_NODE_H
