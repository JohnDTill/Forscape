set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Darwin)

# Always link LGPL dependencies dynamically for license compliance
if(PORT MATCHES "^(gmp|mpfr|flint)$")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
