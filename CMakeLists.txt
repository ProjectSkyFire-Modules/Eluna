#
# This file is part of Project SkyFire https://www.projectskyfire.org.
# See LICENSE.md file for Copyright information
#

add_subdirectory(dep/lualib)
target_link_libraries(modules mod_eluna_lua)
target_compile_definitions(modules PRIVATE ELUNA_TRINITY ELUNA_SKYFIRE ELUNA_EXPANSION=4)

if(SKYFIRE_BUILD_TESTS)
  add_executable(eluna_script_map_id_tests tests/ScriptMapIdTests.cpp)
  target_include_directories(eluna_script_map_id_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
  add_test(NAME eluna_script_map_id_tests COMMAND eluna_script_map_id_tests)
endif()

# Keep asset staging owned by the module rather than the game target.
if(WIN32)
  if(MSVC)
    set(ELUNA_SCRIPT_DEST "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/lua_scripts")
  else()
    set(ELUNA_SCRIPT_DEST "${CMAKE_BINARY_DIR}/bin/lua_scripts")
  endif()
  add_custom_target(mod_eluna_assets
    COMMAND ${CMAKE_COMMAND} -E make_directory "${ELUNA_SCRIPT_DEST}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/scripts" "${ELUNA_SCRIPT_DEST}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/extensions" "${ELUNA_SCRIPT_DEST}/extensions"
    VERBATIM)
  add_dependencies(modules mod_eluna_assets)
  install(DIRECTORY scripts/ DESTINATION lua_scripts)
  install(DIRECTORY extensions DESTINATION lua_scripts)
else()
  install(DIRECTORY scripts/ DESTINATION ${CONF_DIR}/lua_scripts)
  install(DIRECTORY extensions DESTINATION ${CONF_DIR}/lua_scripts)
endif()
