#ifndef TYPESET_MARKERLINK_H
#define TYPESET_MARKERLINK_H

#include <typeset_construct.h>

namespace Forscape {

class Module;

namespace Typeset {

class Editor;
class Line;

class MarkerLink final : public Construct {
private:
    std::string text;
    size_t line_id;
    Editor& editor;
    Module& module;

public:
    MarkerLink(Line& line, Editor& editor, Module& module);
    MarkerLink(const std::string& text, size_t line_id, Editor& editor, Module& module);

    virtual char constructCode() const noexcept override;
    virtual void writePrefix(std::string& out) const noexcept override;
    size_t serialChars() const noexcept override;
    virtual void writeString(std::string& out) const noexcept override;
    virtual bool writeUnicode(std::string& out, int8_t script) const noexcept override;
    virtual void onClick(Controller& controller, double, double) noexcept override;
    virtual void updateSizeFromChildSizes() noexcept override;
    virtual void paintSpecific(Painter& painter) const override;
};

}

}

#endif // TYPESET_MARKERLINK_H
