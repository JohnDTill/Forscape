#include "forscape_settings_diff_dialog.h"

#include "forscape_settings.h"
#include "forscape_settings_colour_palette.h"
#include "forscape_settings_diff.h"

#include <QApplication>
#include <iostream>

void initialisePalette() {
    Forscape::SettingsPalettes palette;
    palette.symbolic.background = QColor("limegreen");
    palette.symbolic.foreground = QColor("black");
    palette.semi_symbolic.background = QColor("mediumspringgreen");
    palette.semi_symbolic.foreground = QColor("black");
    palette.numeric.background = QColor("teal");
    palette.numeric.foreground = QColor("black");
    palette.error.background = QColor("tomato");
    palette.error.foreground = QColor("white");
    palette.ignore.background = QColor("gainsboro");
    palette.ignore.foreground = QColor("black");
    palette.warn.background = QColor("orange");
    palette.warn.foreground = QColor("black");
    Forscape::setSettingsColourPalette(palette);
}

int main(int argc, char* argv[]){
    QApplication application(argc, argv);
    application.setWindowIcon(QIcon("./lambda.ico"));

    initialisePalette();

    Forscape::ScopedSettings settings;
    Forscape::SettingsDiff nondefault_inherited = Forscape::SettingsDiff::fromString(
        "LeadingDecimalPlace=Error,ScopeShadowing=Error");
    settings.link(nondefault_inherited);

    Forscape::SettingsDiff diff = Forscape::SettingsDiff::fromString(
        "UnusedVariable=Error,ScopeShadowing=Warn,TransposeT=Ignore,IrrationalConversion=FullSymbolic");
    settings.link(diff);

    const Forscape::SettingsDiff result = Forscape::SettingsDiffDialog::execute(diff);

    std::string diff_str;
    result.writeString(diff_str);
    std::cout << "Diff on exit: " << diff_str << std::endl;

    return 0;
}
