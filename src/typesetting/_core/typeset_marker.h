#ifndef TYPESET_MARKER_H
#define TYPESET_MARKER_H

#include <forscape_common.h>
#include <filesystem>
#include <inttypes.h>
#include <string_view>

namespace Forscape {

namespace Typeset {

class Line;
class Model;
class Phrase;
class Subphrase;
class Text;

// This is used for persistent links where the source document may change.
struct PersistentMarker {
    std::filesystem::path filepath;
    size_t line_index;
    size_t text_index;
    size_t string_index;
};

struct Marker{
    Marker();
    Marker(const Model* model) noexcept;
    Marker(Text* t, size_t i) noexcept;
    Marker(const Marker&) noexcept = default;
    Marker(Marker&&) noexcept = default;
    Marker& operator=(const Marker&) noexcept = default;
    bool precedesInclusive(const Marker& other) const noexcept;
    void setToFrontOf(Text* t) noexcept;
    void setToBackOf(Text* t) noexcept;
    void setToFrontOf(const Phrase* p) noexcept;
    void setToBackOf(const Phrase* p) noexcept;
    bool isTopLevel() const noexcept;
    bool isNested() const noexcept;
    char charRight() const noexcept;
    char charLeft() const noexcept;
    Phrase* phrase() const noexcept;
    Subphrase* subphrase() const noexcept;
    Line* getLine() const noexcept;
    Line* parentAsLine() const noexcept;
    Line* nextLine() const noexcept;
    Line* prevLine() const noexcept;
    bool atTextEnd() const noexcept;
    bool atTextStart() const noexcept;
    bool notAtTextEnd() const noexcept;
    bool notAtTextStart() const noexcept;
    bool atFirstTextInPhrase() const noexcept;
    void incrementCodepoint() noexcept;
    void decrementCodepoint() noexcept;
    void incrementGrapheme() noexcept;
    void decrementGrapheme() noexcept;
    void incrementToNextWord() noexcept;
    void decrementToPrevWord() noexcept;
    bool operator==(const Marker& other) const noexcept;
    bool operator!=(const Marker& other) const noexcept;
    size_t countSpacesLeft() const noexcept;
    size_t countSpacesRight() const noexcept;
    std::string_view checkKeyword() const noexcept;
    uint32_t codepointLeft() const noexcept;
    uint32_t codepointRight() const noexcept;
    bool onlySpacesLeft() const noexcept;
    std::string_view strRight() const noexcept;
    std::string_view strLeft() const noexcept;
    bool compareRight(const Marker& other) const noexcept;
    bool compareLeft(const Marker& other) const noexcept;
    Model* getModel() const noexcept;
    bool goToCommandStart() noexcept;
    PersistentMarker getPersistent() const;

    #ifndef FORSCAPE_TYPESET_HEADLESS
    double x() const;
    double y() const noexcept;
    double yBot() const noexcept;
    void setToPointOf(Text* t, double setpoint);
    void setToLeftOf(Text* t, double setpoint);
    std::pair<size_t, size_t> cacheIndices() const noexcept;
    size_t cacheIndexLeft() const noexcept;
    size_t cacheIndexRight() const noexcept;
    #endif

    #ifndef NDEBUG
    bool inValidState() const noexcept;
    #endif

    size_t absoluteIndexInPhrase() const noexcept;
    static Marker fromAbsoluteIndex(const Phrase& p, size_t absolute_index) noexcept;

    //Scanner / Parser
    uint32_t advance() noexcept;
    bool peek(char ch) const noexcept;
    void skipWhitespace() noexcept;
    uint32_t scan() noexcept;
    uint32_t scanGlyph() noexcept;
    void selectToIdentifierEnd() noexcept;
    void selectToNumberEnd() noexcept;
    bool selectToStringEnd() noexcept;

    Text* text = nullptr;
    size_t index = NONE;
};

}

}

template<> struct std::hash<Forscape::Typeset::Marker> {
    std::size_t operator()(const Forscape::Typeset::Marker& marker) const noexcept {
        std::size_t h1 = std::hash<void*>{}(marker.text);
        std::size_t h2 = std::hash<size_t>{}(marker.index);
        return h1 ^ (h2 << 1); // or use boost::hash_combine (see Discussion) https://en.cppreference.com/w/Talk:cpp/utility/hash
    }
};

#endif // TYPESET_MARKER_H
