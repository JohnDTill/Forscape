set(META ${CMAKE_SOURCE_DIR}/meta)
set(SRC ${CMAKE_CURRENT_SOURCE_DIR})
set(GEN ${SRC}/generated)
set(UTILS ${SRC}/utility)
set(TYPESETTING ${SRC}/typesetting)
set(TYPE_CORE ${TYPESETTING}/_core)
set(CONSTRUCT ${TYPESETTING}/constructs)
set(COMMAND ${TYPESETTING}/commands)
set(WIDGETS ${TYPESETTING}/widgets)
set(COMPILER_DIR ${SRC}/compiler)
set(STAGES ${COMPILER_DIR}/stages)
set(TYPESYSTEM_DIR ${COMPILER_DIR}/typesystem)
set(VALUESYSTEM_DIR ${COMPILER_DIR}/valuesystem)
set(VM_DIR ${SRC}/virtualmachine)
set(MESSAGES_DIR ${SRC}/messages)

set(GEN_FILES
    ${GEN}/code_ast_fields.cpp
    ${GEN}/code_ast_fields.h
    ${GEN}/code_error_types.h
    ${GEN}/code_parsenode_ops.h
    ${GEN}/code_tokentype.h
    ${GEN}/construct_codes.h
    ${GEN}/semantic_tags.h
    ${GEN}/typeset_closesymbol.h
    ${GEN}/typeset_keywords.cpp
    ${GEN}/typeset_keywords.h
    ${GEN}/typeset_shorthand.cpp
    ${GEN}/typeset_shorthand.h
    ${GEN}/typeset_themes.cpp
    ${GEN}/typeset_themes.h
    ${GEN}/unicode_subscripts.h
    ${GEN}/unicode_superscripts.h
)
set_source_files_properties(${GEN_FILES} PROPERTIES SKIP_AUTOGEN ON)

add_custom_target(
    Forscape_codegen ALL
    COMMAND ${Python3_EXECUTABLE} all.py
    WORKING_DIRECTORY ${META}
    BYPRODUCTS ${GEN_FILES}
    COMMENT "Performing Forscape codegen"
)

# ------------------------------------------------------------------------------
# Layer 1: Headless Semantics & Utilities (no Qt dependency)
# ------------------------------------------------------------------------------
set(HEADLESS_UTILITY_FILES
    ${UTILS}/forscape_common.h
    ${UTILS}/forscape_monotonic_arena.h
    ${UTILS}/forscape_serial.h
    ${UTILS}/forscape_unicode.h
    ${UTILS}/typeset_to_unicode_helpers.h
    ${UTILS}/unicode_zerowidth.h
)

set(TYPESYSTEM_FILES
    ${TYPESYSTEM_DIR}/forscape_typekind.h
    ${TYPESYSTEM_DIR}/forscape_typesystem.cpp
    ${TYPESYSTEM_DIR}/forscape_typesystem.h
)

set(VALUESYSTEM_FILES
    ${VALUESYSTEM_DIR}/forscape_valuesystem.cpp
    ${VALUESYSTEM_DIR}/forscape_valuesystem.h
)

add_library(ForscapeSemanticsLib STATIC
    ${HEADLESS_UTILITY_FILES}
    ${TYPESYSTEM_FILES}
    ${VALUESYSTEM_FILES}
)
add_library(Forscape::Semantics ALIAS ForscapeSemanticsLib)
add_dependencies(ForscapeSemanticsLib Forscape_codegen)

target_include_directories(ForscapeSemanticsLib
    PUBLIC
        ${UTILS}
        ${GEN}
        ${TYPESYSTEM_DIR}
        ${VALUESYSTEM_DIR}
        ${PARALLEL_HASHMAP_INCLUDE_DIRS}
)

target_link_libraries(ForscapeSemanticsLib
    PUBLIC
        KiCAS2::Numeric
        Forscape::Settings
)
forscape_apply_compiler_options(ForscapeSemanticsLib)

# ------------------------------------------------------------------------------
# Layer 2: IDE & Language Engine (Typesetting + Compiler + Virtual Machine)
# ------------------------------------------------------------------------------
set(TYPESET_CORE_FILES
    ${TYPE_CORE}/typeset_command.h
    ${TYPE_CORE}/typeset_construct.cpp
    ${TYPE_CORE}/typeset_construct.h
    ${TYPE_CORE}/typeset_controller.cpp
    ${TYPE_CORE}/typeset_controller.h
    ${TYPE_CORE}/typeset_line.cpp
    ${TYPE_CORE}/typeset_line.h
    ${TYPE_CORE}/typeset_marker.cpp
    ${TYPE_CORE}/typeset_marker.h
    ${TYPE_CORE}/typeset_model.cpp
    ${TYPE_CORE}/typeset_model.h
    ${TYPE_CORE}/typeset_painter.h
    ${TYPE_CORE}/typeset_painter_qt.cpp
    ${TYPE_CORE}/typeset_parser.cpp
    ${TYPE_CORE}/typeset_parser.h
    ${TYPE_CORE}/typeset_phrase.cpp
    ${TYPE_CORE}/typeset_phrase.h
    ${TYPE_CORE}/typeset_selection.cpp
    ${TYPE_CORE}/typeset_selection.h
    ${TYPE_CORE}/typeset_subphrase.cpp
    ${TYPE_CORE}/typeset_subphrase.h
    ${TYPE_CORE}/typeset_syntax.h
    ${TYPE_CORE}/typeset_text.cpp
    ${TYPE_CORE}/typeset_text.h
)

set(CONSTRUCT_FILES
    ${CONSTRUCT}/typeset_accentbar.cpp
    ${CONSTRUCT}/typeset_accentbar.h
    ${CONSTRUCT}/typeset_accentbreve.h
    ${CONSTRUCT}/typeset_accentdddot.h
    ${CONSTRUCT}/typeset_accentddot.h
    ${CONSTRUCT}/typeset_accentdot.h
    ${CONSTRUCT}/typeset_accenthat.h
    ${CONSTRUCT}/typeset_accenttilde.h
    ${CONSTRUCT}/typeset_big_integral.h
    ${CONSTRUCT}/typeset_big_symbol.h
    ${CONSTRUCT}/typeset_binomial.h
    ${CONSTRUCT}/typeset_cases.h
    ${CONSTRUCT}/typeset_dualscript.h
    ${CONSTRUCT}/typeset_fraction.h
    ${CONSTRUCT}/typeset_inf.h
    ${CONSTRUCT}/typeset_integral_preference.h
    ${CONSTRUCT}/typeset_limit.h
    ${CONSTRUCT}/typeset_markerlink.cpp
    ${CONSTRUCT}/typeset_markerlink.h
    ${CONSTRUCT}/typeset_matrix.h
    ${CONSTRUCT}/typeset_max.h
    ${CONSTRUCT}/typeset_min.h
    ${CONSTRUCT}/typeset_nrt.h
    ${CONSTRUCT}/typeset_settings.cpp
    ${CONSTRUCT}/typeset_settings.h
    ${CONSTRUCT}/typeset_sqrt.h
    ${CONSTRUCT}/typeset_subscript.h
    ${CONSTRUCT}/typeset_sup.h
    ${CONSTRUCT}/typeset_superscript.h
)

set(COMMAND_FILES
    ${COMMAND}/typeset_command_change_settings.cpp
    ${COMMAND}/typeset_command_change_settings.h
    ${COMMAND}/typeset_command_comment.cpp
    ${COMMAND}/typeset_command_comment.h
    ${COMMAND}/typeset_command_global_edit.cpp
    ${COMMAND}/typeset_command_global_edit.h
    ${COMMAND}/typeset_command_indent.cpp
    ${COMMAND}/typeset_command_indent.h
    ${COMMAND}/typeset_command_line.cpp
    ${COMMAND}/typeset_command_line.h
    ${COMMAND}/typeset_command_list.cpp
    ${COMMAND}/typeset_command_list.h
    ${COMMAND}/typeset_command_pair.cpp
    ${COMMAND}/typeset_command_pair.h
    ${COMMAND}/typeset_command_phrase.cpp
    ${COMMAND}/typeset_command_phrase.h
    ${COMMAND}/typeset_command_rename_file.cpp
    ${COMMAND}/typeset_command_rename_file.h
    ${COMMAND}/typeset_command_replace_construct.h
    ${COMMAND}/typeset_command_text.cpp
    ${COMMAND}/typeset_command_text.h
    ${COMMAND}/typeset_insert_chars.cpp
    ${COMMAND}/typeset_insert_chars.h
    ${COMMAND}/typeset_remove_chars.cpp
    ${COMMAND}/typeset_remove_chars.h
)

set(WIDGET_FILES
    ${WIDGETS}/typeset_console.cpp
    ${WIDGETS}/typeset_console.h
    ${WIDGETS}/typeset_editor.cpp
    ${WIDGETS}/typeset_editor.h
    ${WIDGETS}/typeset_editor_scrollbar.cpp
    ${WIDGETS}/typeset_editor_scrollbar.h
    ${WIDGETS}/typeset_label.cpp
    ${WIDGETS}/typeset_label.h
    ${WIDGETS}/typeset_line_edit.cpp
    ${WIDGETS}/typeset_line_edit.h
    ${WIDGETS}/typeset_recommender.cpp
    ${WIDGETS}/typeset_recommender.h
    ${WIDGETS}/typeset_tooltip.cpp
    ${WIDGETS}/typeset_tooltip.h
    ${WIDGETS}/typeset_view.cpp
    ${WIDGETS}/typeset_view.h
)

set(CODE_STAGES_FILES
    ${STAGES}/00_scanner.cpp
    ${STAGES}/00_scanner.h
    ${STAGES}/01_parser.cpp
    ${STAGES}/01_parser.h
    ${STAGES}/02_03_symbol_lexical_resolver.cpp
    ${STAGES}/02_03_symbol_lexical_resolver.h
    ${STAGES}/04_local_static_eval.cpp
    ${STAGES}/04_local_static_eval.h
    ${STAGES}/05_global_static_eval.cpp
    ${STAGES}/05_global_static_eval.h
    ${STAGES}/06_interpreter.cpp
    ${STAGES}/06_interpreter.h
)

set(COMPILER_FILES
    ${CODE_STAGES_FILES}
    ${COMPILER_DIR}/forscape_code_model.cpp
    ${COMPILER_DIR}/forscape_code_model.h
    ${COMPILER_DIR}/forscape_compiler.cpp
    ${COMPILER_DIR}/forscape_compiler.h
    ${COMPILER_DIR}/forscape_dot_generator.cpp
    ${COMPILER_DIR}/forscape_dot_generator.h
    ${COMPILER_DIR}/forscape_error.cpp
    ${COMPILER_DIR}/forscape_error.h
    ${COMPILER_DIR}/forscape_linker.cpp
    ${COMPILER_DIR}/forscape_linker.h
    ${COMPILER_DIR}/forscape_module.cpp
    ${COMPILER_DIR}/forscape_module.h
    ${COMPILER_DIR}/forscape_parse_tree.cpp
    ${COMPILER_DIR}/forscape_parse_tree.h
    ${COMPILER_DIR}/forscape_program_data.cpp
    ${COMPILER_DIR}/forscape_program_data.h
    ${COMPILER_DIR}/forscape_project.cpp
    ${COMPILER_DIR}/forscape_project.h
    ${COMPILER_DIR}/forscape_token.h
    ${COMPILER_DIR}/forscape_symbol.cpp
    ${COMPILER_DIR}/forscape_symbol.h
    ${COMPILER_DIR}/forscape_symbol_table.cpp
    ${COMPILER_DIR}/forscape_symbol_table.h
    ${COMPILER_DIR}/forscape_threadsafe_module_errors.cpp
    ${COMPILER_DIR}/forscape_threadsafe_module_errors.h
    ${COMPILER_DIR}/forscape_thread_shared_resources.cpp
    ${COMPILER_DIR}/forscape_thread_shared_resources.h
    ${COMPILER_DIR}/typeset_code_model_cache.h
)

set(VM_FILES
    ${VM_DIR}/forscape_vm.cpp
    ${VM_DIR}/forscape_vm.h
    ${VM_DIR}/forscape_vm_value.cpp
    ${VM_DIR}/forscape_vm_value.h
)

set(MESSAGE_FILES
    ${MESSAGES_DIR}/forscape_message.h
)

add_library(ForscapeCoreLib STATIC
    ${GEN_FILES}
    ${TYPESET_CORE_FILES}
    ${CONSTRUCT_FILES}
    ${COMMAND_FILES}
    ${WIDGET_FILES}
    ${COMPILER_FILES}
    ${VM_FILES}
    ${MESSAGE_FILES}
    ${UTILS}/qt_compatability.h
    ${SRC}/qgraphvizcall.h
)
add_library(Forscape::Core ALIAS ForscapeCoreLib)
add_dependencies(ForscapeCoreLib Forscape_codegen)

set_target_properties(ForscapeCoreLib PROPERTIES
    AUTOMOC ON
    AUTOUIC ON
)

target_include_directories(ForscapeCoreLib
    PUBLIC
        ${SRC}
        ${TYPESETTING}
        ${TYPE_CORE}
        ${CONSTRUCT}
        ${COMMAND}
        ${WIDGETS}
        ${COMPILER_DIR}
        ${STAGES}
        ${VM_DIR}
        ${MESSAGES_DIR}
)

target_link_libraries(ForscapeCoreLib
    PUBLIC
        Forscape::Semantics
        Forscape::QtSettings
        Qt${QT_VERSION_MAJOR}::Widgets
        Qt${QT_VERSION_MAJOR}::Svg
        Eigen3::Eigen
        readerwriterqueue::readerwriterqueue
        rapidfuzz::rapidfuzz
        Threads::Threads
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    target_link_libraries(ForscapeCoreLib PUBLIC Qt${QT_VERSION_MAJOR}::SvgWidgets)
else()
    target_compile_definitions(ForscapeCoreLib PUBLIC QT5)
endif()

forscape_apply_compiler_options(ForscapeCoreLib)
