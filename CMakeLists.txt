cmake_minimum_required(VERSION 3.16)
project(arxml_tui CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Add FTXUI
add_subdirectory(FTXUI)

# Define your executable
add_executable(arxmldiff arxml_tui.cpp)

# Link FTXUI
target_link_libraries(arxmldiff ftxui::screen ftxui::dom ftxui::component)
