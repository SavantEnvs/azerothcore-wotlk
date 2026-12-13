# Mayhem targets on top of upstream's `common` library. MAYHEM_MODE selects:
#   fuzz -> libFuzzer harnesses + their -standalone reproducers (sanitized build)
#   test -> upstream's own unit_tests suite (all of src/test; normal flags)
set(_MH ${CMAKE_SOURCE_DIR}/mayhem)
if(MAYHEM_MODE STREQUAL "fuzz")
  # Third-party code vendored in deps/ stays uninstrumented (like an apt library), so the fuzzer
  # explores AzerothCore's own code. (g3dlite's System::free also calls through a NULL
  # BufferPool during static destruction, which a halting UBSan reports at every process exit.)
  # Detour stays instrumented: dtNavMesh::addTile is the parser behind fuzz_mmap_tile.
  foreach(dep g3dlib fmt sfmt argon2 zlib bzip2)
    if(TARGET ${dep})
      get_target_property(_type ${dep} TYPE)
      get_target_property(_imported ${dep} IMPORTED)
      if(NOT _imported AND NOT _type STREQUAL "INTERFACE_LIBRARY")
        target_compile_options(${dep} PRIVATE -fno-sanitize=all)
      endif()
    endif()
  endforeach()
  separate_arguments(_FUZZ_ENGINE UNIX_COMMAND "$ENV{LIB_FUZZING_ENGINE}")
  add_library(mayhem_lsan_off OBJECT ${MAYHEM_LSAN_OFF})
  add_library(mayhem_standalone_main OBJECT $ENV{STANDALONE_FUZZ_MAIN})
  set_source_files_properties($ENV{STANDALONE_FUZZ_MAIN} PROPERTIES LANGUAGE C)
  foreach(h fuzz_dbc fuzz_vmap_model fuzz_vmap_tree fuzz_mmap_tile fuzz_config)
    add_executable(${h} ${_MH}/harnesses/${h}.cpp $<TARGET_OBJECTS:mayhem_lsan_off>)
    target_include_directories(${h} PRIVATE ${CMAKE_SOURCE_DIR}/src/server/shared/DataStores)
    target_link_libraries(${h} PRIVATE acore-core-interface common)
    target_link_options(${h} PRIVATE ${_FUZZ_ENGINE})
    add_executable(${h}-standalone ${_MH}/harnesses/${h}.cpp
      $<TARGET_OBJECTS:mayhem_lsan_off> $<TARGET_OBJECTS:mayhem_standalone_main>)
    target_include_directories(${h}-standalone PRIVATE ${CMAKE_SOURCE_DIR}/src/server/shared/DataStores)
    target_link_libraries(${h}-standalone PRIVATE acore-core-interface common)
  endforeach()
elseif(MAYHEM_MODE STREQUAL "test")
  # Upstream's full unit_tests suite (src/test/CMakeLists.txt: all of src/test + mocks, linked
  # to `game`, gtest_main and gmock_main), as upstream CI runs it. Upstream's googletest.cmake
  # downloads googletest at configure time (BUILD_TESTING=ON), so the build keeps
  # BUILD_TESTING=OFF and supplies the gtest_main/gmock_main names from Debian's
  # libgtest-dev/libgmock-dev instead.
  find_package(GTest REQUIRED)
  add_library(gtest_main INTERFACE)
  target_link_libraries(gtest_main INTERFACE GTest::gtest_main)
  add_library(gmock_main INTERFACE)
  target_link_libraries(gmock_main INTERFACE GTest::gmock_main)
  enable_testing()
  add_subdirectory(${CMAKE_SOURCE_DIR}/src/test ${CMAKE_BINARY_DIR}/src/test)
endif()
