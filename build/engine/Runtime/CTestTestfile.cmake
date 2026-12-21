# CMake generated Testfile for 
# Source directory: D:/Github/Engine/Runtime
# Build directory: D:/Github/Engine/build/engine/Runtime
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[core]=] "D:/Github/Engine/build/engine/Runtime/CoreTests.exe" "D:/Github/Engine/Runtime/assets")
set_tests_properties([=[core]=] PROPERTIES  _BACKTRACE_TRIPLES "D:/Github/Engine/Runtime/CMakeLists.txt;24;add_test;D:/Github/Engine/Runtime/CMakeLists.txt;0;")
add_test([=[gpu-d3d11]=] "D:/Github/Engine/build/engine/Runtime/RenderTests.exe" "d3d11" "D:/Github/Engine/ThirdParty/bgfx/examples/runtime/shaders" "D:/Github/Engine/Runtime")
set_tests_properties([=[gpu-d3d11]=] PROPERTIES  TIMEOUT "30" _BACKTRACE_TRIPLES "D:/Github/Engine/Runtime/CMakeLists.txt;30;add_test;D:/Github/Engine/Runtime/CMakeLists.txt;0;")
add_test([=[gpu-vk]=] "D:/Github/Engine/build/engine/Runtime/RenderTests.exe" "vk" "D:/Github/Engine/ThirdParty/bgfx/examples/runtime/shaders" "D:/Github/Engine/Runtime")
set_tests_properties([=[gpu-vk]=] PROPERTIES  TIMEOUT "30" _BACKTRACE_TRIPLES "D:/Github/Engine/Runtime/CMakeLists.txt;30;add_test;D:/Github/Engine/Runtime/CMakeLists.txt;0;")
add_test([=[gpu-gl]=] "D:/Github/Engine/build/engine/Runtime/RenderTests.exe" "gl" "D:/Github/Engine/ThirdParty/bgfx/examples/runtime/shaders" "D:/Github/Engine/Runtime")
set_tests_properties([=[gpu-gl]=] PROPERTIES  TIMEOUT "30" _BACKTRACE_TRIPLES "D:/Github/Engine/Runtime/CMakeLists.txt;30;add_test;D:/Github/Engine/Runtime/CMakeLists.txt;0;")
subdirs("jolt")
