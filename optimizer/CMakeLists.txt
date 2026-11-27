cmake_minimum_required(VERSION 3.20)
project(ExaV5Optimizer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT MSVC)
    message(FATAL_ERROR "仅支持 MSVC（原程序为 MSVC x64 构建）")
endif()

include(FetchContent)
FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

set(WEBVIEW2_ROOT "${CMAKE_SOURCE_DIR}/third_party/webview2" CACHE PATH "WebView2 SDK root")

set(SRC_DIR "${CMAKE_SOURCE_DIR}")

add_executable(ExaV5 WIN32
    src/main.cpp
    src/Hwid.cpp
    src/Security.cpp
    src/Shell.cpp
    src/License.cpp
    src/Optimizer.cpp
    src/Pages.cpp
    src/WebView2Host.cpp
    src/Ipc.cpp
    src/Log.cpp
    src/app.rc
)

target_include_directories(ExaV5 PRIVATE
    "${SRC_DIR}/src"
    "${WEBVIEW2_ROOT}/build/native/include"
)

target_link_directories(ExaV5 PRIVATE "${WEBVIEW2_ROOT}/build/native/x64")
target_link_libraries(ExaV5 PRIVATE
    nlohmann_json::nlohmann_json
    webview2loader
    winhttp bcrypt crypt32 wbemuuid ole32 oleaut32 shell32 advapi32 user32 gdi32
)

set_target_properties(ExaV5 PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreadedDLL"
)
target_compile_options(ExaV5 PRIVATE /O2 /utf-8 /GR- /EHa)

add_custom_command(TARGET ExaV5 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${WEBVIEW2_ROOT}/build/native/x64/WebView2Loader.dll"
        "$<TARGET_FILE_DIR:ExaV5>/WebView2Loader.dll"
)
