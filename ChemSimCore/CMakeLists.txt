cmake_minimum_required(VERSION 3.20)
project(ChemSimCore VERSION 3.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
 set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
 add_compile_options(/W4 /utf-8)
else()
 add_compile_options(-Wall -Wextra -Werror)
endif()
# Use the same JSON for the optional disk overrides and UFS defaults.
# Line-sized literals avoid MSVC's single-string length limit.
set(V3_DATA species equilibria redox_half_reactions reactions_unified organic)
set(embedded "#pragma once\nnamespace chem::defaults {\n")
foreach(table IN LISTS V3_DATA)
 set(path "${CMAKE_CURRENT_SOURCE_DIR}/data/${table}.json")
 set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
 file(READ "${path}" content)
 string(REPLACE "\n" ")json\"\nR\"json(" content "${content}")
 string(APPEND embedded "inline constexpr char ${table}[] = R\"json(${content})json\";\n")
endforeach()
string(APPEND embedded "}\n")
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/catalog_defaults.hpp" CONTENT "${embedded}")

set(CHEMSIM_SOURCES
  src/api/c_api_gas.cpp
  src/api/c_api_instruments.cpp
  src/api/c_api_transfer.cpp
  src/api/c_api_vessel.cpp
  src/api/c_api_v3.cpp
  src/api/vessel_batch.cpp
  src/career/contracts.cpp
  src/career/dispatch.cpp
  src/career/journal.cpp
  src/catalog/catalog_loader.cpp
  src/catalog/species_registry.cpp
  src/optics/spectroscopy.cpp
  src/optics/organic_spectroscopy.cpp
  src/organic/mol_graph.cpp
  src/organic/organic_rewriter.cpp
  src/solvers/acid_base.cpp
  src/solvers/analytical.cpp
  src/solvers/chemistry.cpp
  src/solvers/condition_kinetics.cpp
  src/solvers/equilibrium_solver.cpp
  src/solvers/redox_engine.cpp
  src/solvers/gas_system.cpp
  src/solvers/separation.cpp
  src/solvers/thermal_phase.cpp
)
foreach(target IN ITEMS ChemSimCore ChemSimCoreShared)
 if(target STREQUAL "ChemSimCore")
  add_library(${target} STATIC ${CHEMSIM_SOURCES})
 else()
  add_library(${target} SHARED ${CHEMSIM_SOURCES})
  target_compile_definitions(${target} PRIVATE CHEMSIM_EXPORT)
  set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_NAME ChemSimCore PREFIX "")
 endif()
 target_include_directories(${target} PUBLIC include PRIVATE src "${CMAKE_CURRENT_BINARY_DIR}")
 target_include_directories(${target} SYSTEM PRIVATE third_party)
endforeach()
include(CTest)
if(BUILD_TESTING)
 add_executable(chemsim_tests tests/tests.cpp tests/inorganic.cpp tests/organic.cpp tests/v3_bridge.cpp)
 target_include_directories(chemsim_tests SYSTEM PRIVATE third_party src)
 target_link_libraries(chemsim_tests PRIVATE ChemSimCore)
 add_test(NAME chemistry COMMAND chemsim_tests)
 # Track catalog edits so CTest never runs stale chemistry data.
 foreach(catalog IN ITEMS reagents contracts ${V3_DATA})
  configure_file(data/${catalog}.json data/${catalog}.json COPYONLY)
 endforeach()
endif()
if(MINGW)
 target_link_options(ChemSimCoreShared PRIVATE -static)
 if(BUILD_TESTING)
  target_link_options(chemsim_tests PRIVATE -static)
 endif()
endif()

if(BUILD_TESTING)
 add_executable(chemsim_abi tests/abi.c)
 set_target_properties(chemsim_abi PROPERTIES C_STANDARD 99 C_EXTENSIONS OFF)
 target_link_libraries(chemsim_abi PRIVATE ChemSimCoreShared)
 add_test(NAME c99_abi COMMAND chemsim_abi)
 set_tests_properties(chemistry c99_abi PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
endif()
