#ifndef FORSCAPE_THREAD_SHARED_RESOURCES_H
#define FORSCAPE_THREAD_SHARED_RESOURCES_H

/*
    Thread synchronisation issues are side-stepped by spawning a new CAS thread every update,
    and ensuring that resources used by the CAS thread persist past any GUI thread change.
    This allows the GUI and CAS thread(s) to run asynchronously.
*/

#include "forscape_compiler.h"
#include "forscape_parse_tree.h"
#include "forscape_settings.h"
#include "forscape_symbol_table.h"
#include "forscape_threadsafe_module_errors.h"
#include "forscape_typesystem.h"
#include "forscape_valuesystem.h"
#include <ki_cas_2.h>

namespace Forscape {

namespace Typeset {
class SettingsConstruct;
}

struct ModuleSharedResources;

struct StringViewWrapper {
    const char* str;
    size_t size;

    StringViewWrapper() noexcept = default;
    StringViewWrapper(const char* str, size_t size) noexcept : str(str), size(size) {};
    std::string_view toStrView() const noexcept { return std::string_view(str, size); }

private:
    friend ModuleSharedResources;
    StringViewWrapper(size_t index, size_t size) noexcept :
        str(reinterpret_cast<const char*>(index)), size(size) {};
    void finalise(const char* src_data) noexcept { str = src_data + reinterpret_cast<size_t>(str); }
};

// DO THIS: some of the symbol table finalisation will have invalid addresses now!
//          (minor detail, does not impact design, just need to fix it)

// Resources which are shared between the GUI and CAS threads.
// The GUI has read access, and the CAS has read/write access.
// The CAS is not allowed to allocate or otherwise alter memory address space to ensure valid reads.
// The CAS will only link the ParseTree with additional CAS info when that info has stable memory.
struct ModuleSharedResources {
public:
    ModuleSharedResources() noexcept;
    ~ModuleSharedResources() noexcept;
    void updateParseTreeAndSymbolTableToUsePtrs() noexcept;
    const std::vector<Symbol>& symbols() noexcept;

    void addThreadsafeError(const Error& err);

    Code::ParseTree parse_tree;
    Code::SymbolTable symbol_table;
    // Need to maintain information for resolved global access, which changes for affected files
    // Unresolved access identifiers need to be lifted
    // Any number literal strings need to be parsed / lifted (probably lifted)

    ModuleErrorList error_list;
    const Error* first_error = nullptr;

    Module* module;  // Always valid for the GUI, not necessarily for the runtime
    size_t module_id;

    std::string lifted_source;

    std::vector<StringViewWrapper> lifted_source_str_view;
    std::vector<ParseNode> lifted_source_nodes;

    std::string_view getSource(ParseNode pn) noexcept;
    static std::string_view getSource(const Symbol& sym) noexcept;

    // In general, the source file is not needed because the CAS thread can send a message referring to ParseNode,
    // which the GUI thread can use to lookup the source file string.

    bool is_final;

    /// Main thread

    // Lift source text to reference-counted memory
    void liftSourceAndLinkPn(ParseNode pn);
    void liftSourcePhraseAndLinkPn(ParseNode pn);
    size_t liftSource(const Typeset::Selection& sel);

    ScopedSettings settings;

    void writeSettings(const Typeset::SettingsConstruct& construct, ParseNode pn);
    Typeset::SettingsConstruct* getSettingsConstruct(ParseNode pn) const noexcept;
    SettingsDiffView getSettingsDiff(ParseNode pn) const noexcept;

    void writeValueTooltip(ParseNode pn, std::string& out) const;

    Compiler compiler;
    ValueSystem vs;
    TypeSystem ts;
    KiCAS2::Context* getCasContext();

    ResolutionStatus resolution_status = RS_NotStarted;

private:
    std::vector<size_t> settings_buffer;
    KiCAS2::Context* cas_context = nullptr;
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
