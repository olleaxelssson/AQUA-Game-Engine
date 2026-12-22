# Scripts for objects. Each file registers a component type.
file(GLOB GAME_SCRIPTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../GameScripts/*.cpp")
add_executable(Studio WIN32 EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/main.cpp" "${CMAKE_CURRENT_LIST_DIR}/icons.rc" "${CMAKE_CURRENT_LIST_DIR}/../Player/player.manifest" ${GAME_SCRIPTS})
target_link_libraries(Studio PRIVATE example-common Engine::Runtime comdlg32 shell32 ole32 winmm)
target_compile_definitions(Studio PRIVATE ENTRY_CONFIG_IMPLEMENT_MAIN=1 NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_options(Studio PRIVATE /ENTRY:mainCRTStartup)
# The editor is AQUA.exe in the engine's folder, so that a double-click starts it.
get_filename_component(ENGINE_FOLDER "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set_target_properties(Studio PROPERTIES OUTPUT_NAME AQUA RUNTIME_OUTPUT_DIRECTORY "${ENGINE_FOLDER}" PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cmake/bgfx")
# Symbols for crash call stacks in release builds.
target_compile_options(Studio PRIVATE /Zi /bigobj) # main.cpp includes the whole editor.
target_link_options(Studio PRIVATE /DEBUG /OPT:REF /OPT:ICF)
# Runs a level without Studio. Studio copies it when it exports a game, so both have the same scripts.
add_executable(Player WIN32 EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/../Player/main.cpp" "${CMAKE_CURRENT_LIST_DIR}/../Player/player.manifest" ${GAME_SCRIPTS})
target_link_libraries(Player PRIVATE example-common Engine::Runtime)
target_compile_definitions(Player PRIVATE ENTRY_CONFIG_IMPLEMENT_MAIN=1 NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_options(Player PRIVATE /ENTRY:mainCRTStartup)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
add_custom_command(TARGET Player POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Player>/redist"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} "$<TARGET_FILE_DIR:Player>/redist" VERBATIM)
add_dependencies(Studio Player)
