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
QAction& actionFileUsages() noexcept;
QAction& actionRenameFile() noexcept;
void setupGoToFile(QMenu& menu, Forscape::Module& module);
void goToFile(Forscape::Module& module) noexcept;
void fileOccurences(std::vector<Forscape::Typeset::Selection>& occurences);
std::string fileName();
const std::filesystem::path& filePath() noexcept;
Forscape::Module& goToFileDestination() noexcept;
QAction& actionGoToDefinition() noexcept;
void setupVariable(QMenu& menu, const Forscape::Symbol& symbol, Forscape::Project& project);
const Forscape::Typeset::Selection& varDefinition() noexcept;
void goToDefinition(const Forscape::Symbol& symbol) noexcept;
QAction& actionFindUsages() noexcept;
void varOccurences(std::vector<Forscape::Typeset::Selection>& occurences);
std::string varName();
void findUsages(const Forscape::Symbol& symbol) noexcept;
QAction& actionRenameVar() noexcept;
void renameVariable(const Forscape::Symbol& symbol) noexcept;

QAction& actionFixitTransposeT() noexcept;
void setupFixitTransposeT(QMenu& menu, const Forscape::Error& err);
const Forscape::Typeset::Selection& selectionTransposeT() noexcept;
QAction& actionFixitLeadingDecimal() noexcept;
void setupFixitLeadingDecimal(QMenu& menu, const Forscape::Error& err);
const Forscape::Typeset::Marker& markerLeadingDecimal() noexcept;
QAction& actionGoToShadowedVar() noexcept;
void setupShadowedGoto(QMenu& menu, const Forscape::Selection& shadowed);
const Forscape::Typeset::Selection& shadowedVar() noexcept;
QAction& actionGoToShadowingVar() noexcept;
void setupShadowingGoto(QMenu& menu, const Forscape::Selection& shadowing);
const Forscape::Typeset::Selection& shadowingVar() noexcept;

void setupModuleDotView(QMenu& menu, Forscape::Module& module);
void showModuleDotView();
QAction& actionModuleDotView() noexcept;

void setupProgramDotView(QMenu& menu, Forscape::Project& project);
void showProgramDotView();
QAction& actionProgramDotView() noexcept;

};

#endif  // FORSCAPE_CODE_MODEL_H
