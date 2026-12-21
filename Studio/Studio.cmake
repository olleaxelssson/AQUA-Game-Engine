# Scripts for objects. Each file registers a component type.
file(GLOB GAME_SCRIPTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../GameScripts/*.cpp")
add_executable(Studio WIN32 EXCLUDE_FROM_ALL "${CMAKE_CURRENT_LIST_DIR}/main.cpp" ${GAME_SCRIPTS})
target_link_libraries(Studio PRIVATE example-common Engine::Runtime comdlg32 shell32 ole32 winmm)
target_compile_definitions(Studio PRIVATE ENTRY_CONFIG_IMPLEMENT_MAIN=1 NOMINMAX _CRT_SECURE_NO_WARNINGS)
target_link_options(Studio PRIVATE /ENTRY:mainCRTStartup)
# Symbols for crash call stacks in release builds.
target_compile_options(Studio PRIVATE /Zi)
target_link_options(Studio PRIVATE /DEBUG /OPT:REF /OPT:ICF)
