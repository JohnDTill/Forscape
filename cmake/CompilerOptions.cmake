function(forscape_apply_compiler_options target)
    target_compile_definitions(${target} PUBLIC
        alloc_except=noexcept
        EIGEN_NO_AUTOMATIC_RESIZING
        $<$<CONFIG:Release>:EIGEN_NO_DEBUG>
    )

    if(MSVC)
        target_compile_options(${target} PRIVATE
            /utf-8 /Ob3 /W3 #/WX #EVENTUALLY: address warnings
            $<$<CONFIG:Release>:/Oi /Oy /GL>
            $<$<CONFIG:Debug>:/bigobj> #Often needed to make Eigen unsupported compile
        )
        get_target_property(_target_type ${target} TYPE)
        if(_target_type STREQUAL "EXECUTABLE" OR _target_type STREQUAL "SHARED_LIBRARY")
            target_link_options(${target} PRIVATE
                $<$<CONFIG:Release>:/OPT:REF /OPT:ICF /LTCG>
            )
        endif()
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Debug>:-O1> #Need optimisation for MinGW to compile w/ Eigen unsupported
            -Wall -Wextra -pedantic #-Werror #EVENTUALLY: address warnings
            $<$<CONFIG:Release>:-O3 -fmodulo-sched -fmodulo-sched-allow-regmoves -fgcse-sm -fgcse-las
            -fomit-frame-pointer -funroll-loops -fvisibility=hidden>
        )
        if(MINGW)
            target_link_options(${target} PRIVATE -Wa,-mbig-obj)
        endif()
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -pedantic
            $<$<CONFIG:Release>:-O3 -fomit-frame-pointer -fvisibility=hidden>
        )
    endif()
endfunction()
