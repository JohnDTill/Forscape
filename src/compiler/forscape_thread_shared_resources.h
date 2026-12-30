#ifndef FORSCAPE_THREAD_SHARED_RESOURCES_H
#define FORSCAPE_THREAD_SHARED_RESOURCES_H

/*
    Thread synchronisation issues are side-stepped by spawning a new CAS thread every update,
    and ensuring that resources used by the CAS thread persist past any GUI thread change.
    This allows the GUI and CAS thread(s) to run asynchronously.
*/

#include "forscape_compiler.h"
#include "forscape_monotonic_arena.h"
#include "forscape_parse_tree.h"
#include "forscape_settings.h"
#include "forscape_symbol_table.h"
#include "forscape_threadsafe_module_errors.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <atomic>

namespace Forscape {

namespace Typeset {
class SettingsConstruct;
}

// Resources which are shared between the GUI and CAS threads.
// The GUI has read access, and the CAS has read/write access.
// The CAS is not allowed to allocate or otherwise alter memory address space to ensure valid reads.
// The CAS will only link the ParseTree with additional CAS info when that info has stable memory.
struct ModuleSharedResources {
public:
    ModuleSharedResources() noexcept;
    ~ModuleSharedResources() noexcept;
    void finalizeLocalStage() noexcept;
    const std::vector<Symbol*>& symbols() noexcept;

    void addThreadsafeError(const Error& err);
    void addThreadsafeWarning(const Error& err);

    Code::ParseTree parse_tree;
    Code::SymbolTable symbol_table;
    // Need to maintain information for resolved global access, which changes for affected files
    // Unresolved access identifiers need to be lifted
    // Any number literal strings need to be parsed / lifted (probably lifted)

    ModuleErrorList error_list;
    ModuleErrorList warning_list;
    const Error* first_error = nullptr;

    Module* module;  // Always valid for the GUI, not necessarily for the runtime
    size_t module_id;

    MonotonicArena lifted_source_arena;
    std::vector<std::string_view> lifted_source_views;

    std::string_view getSource(ParseNode pn) const noexcept;
    std::string_view getSource(const Symbol& sym) const noexcept;

    // In general, the source file is not needed because the CAS thread can send a message referring to ParseNode,
    // which the GUI thread can use to lookup the source file string.

    struct DeferredFormat {
        Typeset::Selection sel;
        SemanticType type;
    };

    // Populated on the GUI thread before background compilation starts; read-only afterward.
    std::vector<size_t> import_module_ids;

    // Populated during background compilation; applied on the GUI thread once isCompiled() is true.
    std::vector<DeferredFormat> deferred_formats;
    bool formats_applied = false;

    // Release-stored true once background compilation finishes; acquire-loaded by GUI before reading ts/vs/types.
    std::atomic<bool> is_final{false};

    bool isCompiled() const noexcept { return is_final.load(std::memory_order_acquire); }
    void markCompiled() noexcept { is_final.store(true, std::memory_order_release); }

    /// Main thread

    // Lift source text to reference-counted arena memory (stable addresses from birth)
    void liftSourceAndLinkPn(ParseNode pn);
    void liftSourcePhraseAndLinkPn(ParseNode pn);
    size_t liftSource(const Typeset::Selection& sel);
    size_t liftSourceView(std::string_view src);

    ScopedSettings settings;

    void writeSettings(const Typeset::SettingsConstruct& construct, ParseNode pn);
    Typeset::SettingsConstruct* getSettingsConstruct(ParseNode pn) const noexcept;
    SettingsDiffView getSettingsDiff(ParseNode pn) const noexcept;

    void writeValueTooltip(ParseNode pn, std::string& out) const;

    Compiler compiler;
    ValueSystem vs;
    TypeSystem ts;

    ResolutionStatus resolution_status = RS_NotStarted;

private:
    std::vector<size_t> settings_buffer;
};

typedef std::shared_ptr<ModuleSharedResources> RefCountedModuleSharedResources;

}

#endif  // #define FORSCAPE_THREAD_SHARED_RESOURCES_H
