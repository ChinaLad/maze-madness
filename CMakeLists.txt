cmake_minimum_required(VERSION 4.3)
project(MazeMadness)

set(CMAKE_CXX_STANDARD 20)

include(FetchContent)
FetchContent_Declare(ftxui
        GIT_REPOSITORY https://github.com/ArthurSonzogni/ftxui
        GIT_TAG main # or a specific version like v7.0.1
)
FetchContent_MakeAvailable(ftxui)

add_executable(MazeMadness main.cpp)
target_link_libraries(MazeMadness PRIVATE ftxui::ftxui)