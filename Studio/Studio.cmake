# The window, its input and Dear ImGui, for programs with the engine.
file(GLOB DEAR_IMGUI "${BGFX_DIR}/3rdparty/dear-imgui/*.cpp")
add_library(EngineHost STATIC EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/../Runtime/host/window.cpp" "${CMAKE_CURRENT_LIST_DIR}/../Runtime/host/ui.cpp" ${DEAR_IMGUI})
add_library(Engine::Host ALIAS EngineHost)
target_include_directories(EngineHost PUBLIC "${BGFX_DIR}/3rdparty" PRIVATE "${BGFX_DIR}/examples")
target_link_libraries(EngineHost PUBLIC Engine::Runtime bgfx bimg bimg_decode bx PRIVATE shell32)
target_compile_definitions(EngineHost PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
# Scripts for objects. Each file registers a component type.
file(GLOB GAME_SCRIPTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../GameScripts/*.cpp")
add_executable(Studio WIN32 EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/main.cpp" "${CMAKE_CURRENT_LIST_DIR}/icons.rc" "${CMAKE_CURRENT_LIST_DIR}/../Player/player.manifest" "${CMAKE_CURRENT_BINARY_DIR}/engine.def")
target_link_libraries(Studio PRIVATE Engine::Host comdlg32 shell32 ole32 winmm)
target_compile_definitions(Studio PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_options(Studio PRIVATE /ENTRY:mainCRTStartup)
# The editor is AQUA.exe in the engine's folder, so that a double-click starts it.
get_filename_component(ENGINE_FOLDER "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set_target_properties(Studio PROPERTIES OUTPUT_NAME AQUA RUNTIME_OUTPUT_DIRECTORY "${ENGINE_FOLDER}" PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/cmake/bgfx")
# AQUA loads the scripts from build/GameScripts.dll, again after each build. They call the engine that is in AQUA.exe.
set_target_properties(Studio PROPERTIES ENABLE_EXPORTS ON)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/engine.objects" CONTENT "$<JOIN:$<TARGET_OBJECTS:EngineRuntime>,\n>")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/engine.def"
    COMMAND ${CMAKE_COMMAND} -E __create_def "${CMAKE_CURRENT_BINARY_DIR}/engine.all.def" "${CMAKE_CURRENT_BINARY_DIR}/engine.objects"
    COMMAND ${CMAKE_COMMAND} "-DIN=${CMAKE_CURRENT_BINARY_DIR}/engine.all.def" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/engine.def" -P "${CMAKE_CURRENT_LIST_DIR}/exports.cmake"
    DEPENDS EngineRuntime $<TARGET_OBJECTS:EngineRuntime> "${CMAKE_CURRENT_LIST_DIR}/exports.cmake" VERBATIM)
# Tools for AQUA itself. Not in Player, so exported games do not have them.
file(GLOB GAME_TOOLS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../GameScripts/Tools/*.cpp")
add_library(GameScripts MODULE EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/scripts.cpp" ${GAME_SCRIPTS} ${GAME_TOOLS})
target_link_libraries(GameScripts PRIVATE Studio)
target_include_directories(GameScripts PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../Runtime/include")
target_compile_features(GameScripts PRIVATE cxx_std_20)
set_target_properties(GameScripts PROPERTIES PREFIX "" LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
# Symbols for crash call stacks in release builds.
target_compile_options(Studio PRIVATE /Zi /bigobj) # main.cpp includes the whole editor.
target_link_options(Studio PRIVATE /DEBUG /OPT:REF /OPT:ICF)
# Runs a level without Studio. Studio copies it when it exports a game, so both have the same scripts.
add_executable(Player WIN32 EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/../Player/main.cpp" "${CMAKE_CURRENT_LIST_DIR}/../Player/player.manifest" ${GAME_SCRIPTS})
target_link_libraries(Player PRIVATE Engine::Host)
target_compile_definitions(Player PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_options(Player PRIVATE /ENTRY:mainCRTStartup)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
add_custom_command(TARGET Player POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Player>/redist"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} "$<TARGET_FILE_DIR:Player>/redist" VERBATIM)
add_dependencies(Studio Player)
