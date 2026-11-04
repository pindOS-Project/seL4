cmake_minimum_required(VERSION 3.16)
project(ferrix_posix_smoke C ASM)

# This test is normally added to an seL4 project that has already imported the
# kernel. If it is built standalone, point it at the seL4 fork.
if(NOT TARGET sel4)
    list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/../../")
    find_package(seL4 REQUIRED)
    sel4_import_kernel()
endif()

add_executable(ferrix_posix_smoke src/main.c)

# sel4runtime provides the root-task entry point (main()) and seL4_GetBootInfo().
# muslc provides printf and the rest of the C standard library.
# Both are part of the standard seL4 project scaffolding.
target_link_libraries(ferrix_posix_smoke
    sel4
    sel4runtime
    muslc
)
