set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_LIBRARY_LINKAGE dynamic)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_CMAKE_SYSTEM_NAME Linux)
set(VCPKG_BUILD_TYPE release)

# Need to set flags to resolve GMP 6.3.0 / gcc 15 incompability
# gcc 15 defaults to C23 standard which removes capability to prototype functions
# by name without specifying their signature. GMP <=6.3.0 relied on this capability.
set(VCPKG_C_FLAGS "-std=gnu17")
set(VCPKG_CXX_FLAGS "")