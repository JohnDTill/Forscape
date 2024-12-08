#ifndef FORSCAPE_PROJECT_H
#define FORSCAPE_PROJECT_H

#include "forscape_common.h"
#include "forscape_module.h"

namespace Forscape {

class Project {
public:
    void reparse(const std::vector<Module*> edited_modules);

private:
    std::vector<Module*> identifyDependentModules(const std::vector<Module*>& edited_modules) const;
};

}

#endif // FORSCAPE_PROJECT_H
