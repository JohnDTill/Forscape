#ifndef FORSCAPE_THREADSAFE_MODULE_ERRORS_H
#define FORSCAPE_THREADSAFE_MODULE_ERRORS_H

#include <forscape_common.h>
#include "forscape_error.h"

namespace Forscape {

class ModuleErrorList;

class ModuleError {
private:
    ModuleError* next = nullptr;
    Error error;
    friend ModuleErrorList;

public:
    ModuleError(const Error& error) noexcept : error(error) {}
    const ModuleError* getNext() const noexcept { return next; }
    const Error& getError() const noexcept { return error; }
};

/// This specialised data structure allows concurrent, asynchronous writing in the module compilation
/// thread and reading in the main thread.
class ModuleErrorList {
private:
    const ModuleError* head = nullptr;
    ModuleError* tail = nullptr;

    void link(ModuleError& module_error, const Error& error) {
        module_error.error = error;
        tail->next = &module_error;
        tail = tail->next;
    }

public:
    const ModuleError* getHead() const noexcept { return head; }

    void addError(const Error& error) {
        ModuleError* module_error = new ModuleError(error);

        if(tail){
            tail->next = module_error;
            tail = module_error;
        }else{
            head = module_error;
            tail = module_error;
        }
    }
};

}

#endif  // #define FORSCAPE_THREADSAFE_MODULE_ERRORS_H
