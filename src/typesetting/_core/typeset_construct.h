#ifndef TYPESET_CONSTRUCT_H
#define TYPESET_CONSTRUCT_H

#include <construct_codes.h>
#include "forscape_common.h"
#include <cassert>
#include <string>
#include <vector>

#ifndef FORSCAPE_TYPESET_HEADLESS
#include "typeset_code_model_cache.h"
#include "typeset_painter.h"
#endif

#ifdef TYPESET_MEMORY_DEBUG
#include <forscape_common.h>
#endif

#ifndef NDEBUG
#include <iostream>
#endif

namespace Forscape {

namespace Typeset {

class Controller;
class Phrase;
class Selection;
class Subphrase;
class Text;

class Construct {
public:
    #ifdef TYPESET_MEMORY_DEBUG
    static FORSCAPE_UNORDERED_SET<Construct*> all;
    Construct();
    #endif

    virtual ~Construct();
    void setParent(Phrase* p) noexcept;
    Subphrase* front() const noexcept;
    Subphrase* back() const noexcept;
    Text* frontText() const noexcept;
    Text* frontTextAsserted() const noexcept;
    Text* next() const noexcept;
    Text* prev() const noexcept;
    Text* textEnteringFromLeft() const noexcept;
    Text* textEnteringFromRight() const noexcept;
    Text* textRightOfSubphrase(const Subphrase* caller) const noexcept;
    Text* textLeftOfSubphrase(const Subphrase* caller) const noexcept;
    virtual Text* textUp(const Subphrase* caller, double x) const noexcept;
    virtual Text* textDown(const Subphrase* caller, double x) const noexcept;
    virtual size_t serialChars() const noexcept;
    virtual void writeString(std::string& out) const noexcept;
    virtual char constructCode() const noexcept = 0;
    virtual void writePrefix(std::string& out) const noexcept = 0;
    std::string toString() const;
    virtual bool writeUnicode(std::string& out, int8_t script) const noexcept;
    size_t numArgs() const noexcept;
    bool sameContent(const Construct* other) const noexcept;
    void search(const std::string& target, std::vector<Selection>& hits, bool use_case, bool word) const;

    Phrase* parent;
    size_t id;

    #ifdef FORSCAPE_SEMANTIC_DEBUGGING
    std::string toStringWithSemanticTags() const;
    #endif

    #ifndef FORSCAPE_TYPESET_HEADLESS
    virtual void onClick(Controller& controller, double local_x, double local_y) noexcept;
    virtual void onDoubleClick(Controller& controller, double local_x, double local_y) noexcept;
    size_t cacheAt(double x, double y) const noexcept;
    bool contains(double x, double y) const noexcept;
    Construct* constructAt(double x, double y) noexcept;
    Subphrase* argAt(double x, double y) const noexcept;
    uint8_t scriptDepth() const noexcept;
    virtual bool increasesScriptDepth(uint8_t id) const noexcept;
    void updateSize() noexcept;
    virtual void updateSizeFromChildSizes() noexcept = 0;
    void updateLayout() noexcept;
    void paint(Painter& painter) const;
    virtual void paintGrouping(Painter& painter) const;
    double height() const noexcept;
    double width  DEBUG_INIT_STALE;
    double above_center  DEBUG_INIT_STALE;
    double under_center  DEBUG_INIT_STALE;
    double x  DEBUG_INIT_STALE;
    double y  DEBUG_INIT_STALE;

    #ifndef NDEBUG
    void invalidateWidth() noexcept;
    void invalidateDims() noexcept;
    #endif

    struct ContextAction {
        void(*takeAction)(Construct* con, Controller& c, Subphrase* child);
        bool enabled = true;
        const std::string name;

        ContextAction(const std::string& name,
                      void(*takeAction)(Construct* con, Controller& c, Subphrase* child));
    };

    static const std::vector<ContextAction> no_actions;
    virtual const std::vector<ContextAction>& getContextActions(Subphrase*) const noexcept;

    // Not used by the typeset document- solely used to let the code model cache links/info
    ConstructCodeModelCache code_model_cache;
    #endif

    Subphrase* arg(size_t index) const noexcept;
    void setArg(size_t index, Subphrase* p) noexcept;

protected:
    void setupUnaryArg();
    void setupBinaryArgs();
    void setupNAargs(uint16_t n);
    Subphrase* child() const noexcept;
    Subphrase* first() const noexcept;
    Subphrase* second() const noexcept;

    #ifndef FORSCAPE_TYPESET_HEADLESS
    virtual void updateChildPositions() noexcept;
    virtual void paintSpecific(Painter&) const;
    virtual void invalidateX() noexcept;
    virtual void invalidateY() noexcept;
    virtual void invalidatePos() noexcept;
    #endif

    bool hasSmallChild() const noexcept;

    std::vector<Subphrase*> args;

private:
    size_t getSubphraseIndex(const Subphrase* s) const noexcept;
};

}

}

#endif // TYPESET_CONSTRUCT_H
