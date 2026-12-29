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

// DO THIS: how do you deal with only some files being edited/affected?

/*
    Note that the GUI thread will release and replace this object only when the corresponding file is edited.
    Thus there may be multiple CAS threads referring to this object as edits are made which do not effect
    the relevant source file.

    // DO THIS: is this true? Need to understand CAS thread stages.

    04: Local static evaluation for edited files only (this would be dual GUI + 1 CAS ownership)
    05: Global static evaluation for whole-program
    06: Execution

    // DO THIS: how are the CAS threads not writing on top of each other?
    // DO THIS: you need to protect access to the CAS anyway, since it is global!
*/

// DO THIS:
//    make the CAS a class, so multiple threads can have their own instance
//    a thread for each edited file? Deal with finishing local edits.
//        The CAS is doing who-knows-what complicated calculations, so trying to kill it may be difficult.
//        Is this a solved problem? Can a thread pool kill an unresponsive thread? (Although that risks leaking)
//    the global stage uses messages to update the IDE? That prevents ParseTree conflicts

}

#endif  // #define FORSCAPE_THREAD_SHARED_RESOURCES_H
