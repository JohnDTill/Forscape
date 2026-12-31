set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_LIBRARY_LINKAGE dynamic)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_BUILD_TYPE release)
# GMP <= 6.3.0 uses K&R prototypes incompatible with GCC 15's default -std=gnu23
set(VCPKG_C_FLAGS "-std=gnu17")
set(VCPKG_CXX_FLAGS "")