cmake_minimum_required(VERSION 3.20)
project(ExaLauncher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT MSVC)
    message(FATAL_ERROR "only MSVC is supported")
endif()

add_executable(ExaLauncher WIN32
    src/main.cpp
    src/common.cpp
    src/hwid.cpp
    src/http.cpp
    src/jsonlite.cpp
    src/filesys.cpp
    src/shellzip.cpp
    src/ui.cpp
)

target_include_directories(ExaLauncher PRIVATE "${CMAKE_SOURCE_DIR}/src")

target_link_libraries(ExaLauncher PRIVATE
    winhttp bcrypt wbemuuid ole32 oleaut32 shell32 advapi32
    user32 gdi32 comctl32
)

set_target_properties(ExaLauncher PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreadedDLL"
)
target_compile_options(ExaLauncher PRIVATE /O2 /utf-8 /GR- /EHa)
