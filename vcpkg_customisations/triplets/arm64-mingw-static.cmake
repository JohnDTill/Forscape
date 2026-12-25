set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_BUILD_TYPE release)
set(VCPKG_ENV_PASSTHROUGH PATH)
set(VCPKG_CMAKE_SYSTEM_NAME MinGW)

# Always link LGPL dependencies dynamically for license compliance
if(PORT MATCHES "^(gmp|mpfr|flint)$")
    set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()

# Disable FLINT LTO on MinGW to avoid GCC PE/COFF duplicate LTO section link failure
if(PORT STREQUAL "flint")
    set(VCPKG_CMAKE_CONFIGURE_OPTIONS "-DIPO_SUPPORTED=OFF")
endif()
