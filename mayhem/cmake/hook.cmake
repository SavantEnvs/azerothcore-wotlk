# Injected with -DCMAKE_PROJECT_INCLUDE (no upstream file is edited): register targets.cmake on
# upstream's own AFTER_SRC_LOAD hook (deps/acore/cmake-utils CU_RUN_HOOK, run by the top-level
# CMakeLists.txt once src/ has been added), so upstream's `common` and `game` targets exist and
# targets.cmake may still call add_subdirectory (which a cmake_language(DEFER) call may not).
set_property(GLOBAL APPEND PROPERTY AFTER_SRC_LOAD "${CMAKE_CURRENT_LIST_DIR}/targets.cmake")
