set(APP ${CMAKE_CURRENT_SOURCE_DIR})
set(BROWSER ${APP}/project_file_interaction)
set(TREEREPORT ${APP}/tree_report)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt6_add_resources(EMBEDDED_RESOURCES ${APP}/resources.qrc)
else()
    qt5_add_resources(EMBEDDED_RESOURCES ${APP}/resources.qrc)
endif()

set(BROWSER_FILES
    ${BROWSER}/project_browser.cpp
    ${BROWSER}/project_browser.h
    ${BROWSER}/project_browser_dir.cpp
    ${BROWSER}/project_browser_dir.h
    ${BROWSER}/project_browser_file.cpp
    ${BROWSER}/project_browser_file.h
    ${BROWSER}/project_browser_item.cpp
    ${BROWSER}/project_browser_item.h
    ${BROWSER}/project_browser_layout.cpp
    ${BROWSER}/project_browser_layout.h
)

set(TREE_REPORT_FILES
    ${TREEREPORT}/file_search.cpp
    ${TREEREPORT}/file_search.h
    ${TREEREPORT}/project_search.cpp
    ${TREEREPORT}/project_search.h
    ${TREEREPORT}/search_hit.cpp
    ${TREEREPORT}/search_hit.h
    ${TREEREPORT}/tree_report_entry.cpp
    ${TREEREPORT}/tree_report_entry.h
    ${TREEREPORT}/tree_report_widget.cpp
    ${TREEREPORT}/tree_report_widget.h
)

set(APP_FILES
    ${APP}/main.cpp
    ${EMBEDDED_RESOURCES}
    ${BROWSER_FILES}
    ${TREE_REPORT_FILES}
    ${APP}/keywordsubstitutioneditor.cpp
    ${APP}/keywordsubstitutioneditor.h
    ${APP}/mainwindow.cpp
    ${APP}/mainwindow.h
    ${APP}/mainwindow.ui
    ${APP}/mathtoolbar.h
    ${APP}/mathtoolbar.cpp
    ${APP}/preferences.cpp
    ${APP}/preferences.h
    ${APP}/preferences.ui
    ${APP}/searchdialog.cpp
    ${APP}/searchdialog.h
    ${APP}/searchdialog.ui
    ${APP}/splitter.cpp
    ${APP}/splitter.h
    ${APP}/symbolsubstitutioneditor.cpp
    ${APP}/symbolsubstitutioneditor.h
)

set(APP_ICON_RESOURCE_WINDOWS "${APP}/forscape.rc")

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(Forscape
        MANUAL_FINALIZATION
        ${APP_FILES}
        $<$<BOOL:${WIN32}>:${APP_ICON_RESOURCE_WINDOWS}>
    )
    target_link_libraries(Forscape PRIVATE Qt${QT_VERSION_MAJOR}::SvgWidgets)
    qt_finalize_executable(Forscape)
else()
    add_executable(Forscape
        ${APP_FILES}
        ${APP_ICON_RESOURCE_WINDOWS}
    )
endif()

target_include_directories(Forscape PRIVATE
    ${APP}
    ${BROWSER}
    ${TREEREPORT}
)

target_link_libraries(Forscape PRIVATE
    Forscape::Core
    Forscape::QtSettings
)

set_target_properties(Forscape PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
    AUTORCC ON
    OUTPUT_NAME ${EXE_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    WIN32_EXECUTABLE $<CONFIG:Release>
    MACOSX_BUNDLE_GUI_IDENTIFIER my.example.com
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
)

forscape_apply_compiler_options(Forscape)

if(MAKE_DEB)
    set_target_properties(Forscape PROPERTIES
        INSTALL_RPATH "$ORIGIN/../lib/forscape"
        BUILD_WITH_INSTALL_RPATH OFF
    )

    install(TARGETS Forscape RUNTIME DESTINATION bin)

    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        install(DIRECTORY "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib/"
            DESTINATION lib/forscape
            FILES_MATCHING
            PATTERN "*.so*"
            PATTERN "cmake" EXCLUDE
            PATTERN "pkgconfig" EXCLUDE
        )
    endif()

    install(FILES "${CMAKE_SOURCE_DIR}/installer/linux/forscape.desktop"
        DESTINATION share/applications
    )
    install(FILES "${CMAKE_SOURCE_DIR}/installer/linux/forscape-mime.xml"
        DESTINATION share/mime/packages
        RENAME forscape.xml
    )
    install(FILES "${APP}/fonts/pi_file.svg"
        DESTINATION share/icons/hicolor/scalable/apps
        RENAME forscape.svg
    )
    install(FILES "${APP}/fonts/pi_file.svg"
        DESTINATION share/icons/hicolor/scalable/mimetypes
        RENAME text-x-forscape.svg
    )
    install(FILES "${CMAKE_SOURCE_DIR}/LICENSE"
        DESTINATION share/doc/forscape
        RENAME copyright
    )

    include(${CMAKE_SOURCE_DIR}/cmake/Packing.cmake)
endif()
