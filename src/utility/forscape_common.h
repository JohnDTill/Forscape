#ifndef FORSCAPE_COMMON_H
#define FORSCAPE_COMMON_H

#include <cstddef>
#include <filesystem>
#include <limits>
#include <parallel_hashmap/phmap.h>
#include <string>
#include <string_view>
#include <unordered_set>

#ifndef NDEBUG
#include <iostream>
#endif

#define FORSCAPE_UNORDERED_MAP phmap::flat_hash_map
#define FORSCAPE_STATIC_MAP const phmap::flat_hash_map
#define FORSCAPE_UNORDERED_SET std::unordered_set
#define FORSCAPE_STATIC_SET const std::unordered_set

namespace Forscape {

template<typename T, typename IN_TYPE>
inline constexpr T debug_cast(IN_TYPE in) noexcept {
    assert(dynamic_cast<T>(in));
    return static_cast<T>(in);
}

namespace Code { struct AstNode; }
using ParseNode = Code::AstNode*;
typedef size_t MemberIndex;
typedef uint32_t TypeIndex;
typedef size_t ValueIndex;
typedef size_t ConstValIndex;
class Module;
struct ModuleSharedResources;
class Program;
struct Message;
extern inline constexpr size_t NONE = std::numeric_limits<size_t>::max();
extern inline constexpr size_t UNKNOWN_SIZE = 0;
extern inline constexpr double STALE = std::numeric_limits<double>::quiet_NaN();

#ifndef NDEBUG
#define DEBUG_INIT_NONE =NONE
#define DEBUG_INIT_ZERO =NONE
#define DEBUG_INIT_NULLPTR =nullptr
#define DEBUG_INIT_UNITIALISED(type) =std::numeric_limits<type>::max()-1
#define DEBUG_INIT_STALE =STALE
#define do_and_assert(x) assert(x)
#define DEBUG_PARAM(x) , x  /* Include this parameter in debug mode */
#define DEBUG_ARG(x) , x  /* Include this argument in debug mode */
#define DEBUG_ONLY(x) x  /* Include this code in debug mode */
#else
#define DEBUG_INIT_NONE
#define DEBUG_INIT_ZERO
#define DEBUG_INIT_NULLPTR
#define DEBUG_INIT_UNITIALISED(type)
#define DEBUG_INIT_STALE
#define do_and_assert(x) x
#define DEBUG_PARAM(x)  /* Do not include this parameter in release mode */
#define DEBUG_ARG(x)  /* Do not include this argument in release mode */
#define DEBUG_ONLY(x)  /* Do not include this code in release mode */
#endif

namespace Code {
class ParseTree;
class Settings;
class SymbolTable;
}

namespace Typeset {
class Construct;
class Controller;
class Model;
class Selection;
}

enum ResolutionStatus {
    RS_NotStarted,
    RS_Queued,
    RS_InProgress,
    RS_Done,
};

inline std::string pathToUtf8(const std::filesystem::path& p) {
    const auto u8 = p.u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

inline std::filesystem::path utf8ToPath(std::string_view s) {
    return std::filesystem::path(std::u8string_view(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

enum AutocompleteCategory {
    AutocompleteDefault,
    AutocompleteTypeset,
    AutocompleteFile,
    AutocompleteFrom,
    AutocompleteFromImport,
};

}

#endif // FORSCAPE_COMMON_H
