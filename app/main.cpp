#include "mainwindow.h"

#include <forscape_code_model.h>
#include <typeset_recommender.h>
#include <typeset_themes.h>
#include <typeset_tooltip.h>
#include <QApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QTranslator>

#ifdef _MSC_VER
#pragma comment(linker, "/ENTRY:wmainCRTStartup")
int wmain(int argc, wchar_t* argv[]){
#else
int main(int argc, char* argv[]){
#endif
    const bool file_supplied = (argc == 2) && argv[1][0] != '-';

    QCoreApplication::setApplicationName("Forscape");
    QCoreApplication::setOrganizationName("AutoMath");
    QCoreApplication::setOrganizationDomain("https://github.com/JohnDTill/Forscape");

    #if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    #endif

    #ifdef _MSC_VER
    std::vector<std::string> args_str;
    args_str.reserve(argc);
    std::vector<char*> args;
    args.reserve(argc);
    for(size_t i = 0; i < argc; i++){
        args_str.push_back(QString::fromWCharArray(argv[i]).toStdString());
        args.push_back(args_str.back().data());
    }

    QApplication a(argc, args.data());
    #else
    QApplication a(argc, argv);
    #endif

    //EVENTUALLY: get translations working
    QTranslator translator;
    #if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    if(translator.load(QLocale::system(), "qtbase", "_", QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
    #else
    if(translator.load(QLocale::system(), "qtbase", "_", QLibraryInfo::location(QLibraryInfo::TranslationsPath)))
    #endif
        a.installTranslator(&translator);

    Forscape::Typeset::setPreset(Forscape::Typeset::PRESET_DEFAULT);
    CodeAction::init();
    Forscape::Typeset::Recommender::init();
    Forscape::Typeset::Tooltip::init();

    MainWindow w;
    if(file_supplied){
        #ifdef _MSC_VER
        QString supplied_path = QString::fromWCharArray(argv[1]);
        #else
        QString supplied_path(argv[1]);
        #endif
        QString abs_path = QFileInfo(supplied_path).absoluteFilePath();
        w.openProject(abs_path);
    }
    w.show();
    auto code = a.exec();

    return code;
}
