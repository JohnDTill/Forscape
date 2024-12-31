#ifndef FORSCAPE_CODE_MODEL_H
#define FORSCAPE_CODE_MODEL_H

#include "forscape_module.h"
class QAction;

namespace Forscape {
typedef Module CodeModel;  // For the purposes of typesetting, we refer to this class as the "CodeModel"
}

namespace CodeAction {

void init();
QAction& actionGoToFile() noexcept;
void setupGoToFile(QMenu& menu, Forscape::Module& module);
void goToFile(Forscape::Module& module);
Forscape::Module& goToFileDestination() noexcept;

};

#endif  // FORSCAPE_CODE_MODEL_H
