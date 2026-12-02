cmake_minimum_required(VERSION 3.16)
project(PromptArena LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

# Vendor dependencies (self-contained, no sudo required)
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/vendor/imgui)
set(GLFW_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/vendor/glfw/include)

add_library(imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_stdlib.cpp
    ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
    ${IMGUI_DIR} ${IMGUI_DIR}/backends ${GLFW_INCLUDE}
)

add_executable(prompt_arena
    src/main.cpp
    src/app_state.cpp
    src/http_client.cpp
)
target_include_directories(prompt_arena PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor
    ${CMAKE_CURRENT_SOURCE_DIR}/vendor/curl
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

set(GLFW_LIBRARY ${CMAKE_CURRENT_SOURCE_DIR}/vendor/glfw/lib/libglfw3.a)
find_library(GL_LIBRARY GL)
find_library(X11_LIBRARY X11)
find_library(XRENDER_LIBRARY Xrender)
find_library(XINERAMA_LIBRARY Xinerama)
find_library(XCURSOR_LIBRARY Xcursor)

# libcurl: runtime .so.4 exists but dev symlink may be missing; use it directly.
set(CURL_LIBRARY "/usr/lib/x86_64-linux-gnu/libcurl.so.4")
if(NOT EXISTS ${CURL_LIBRARY})
    find_library(CURL_LIBRARY NAMES curl libcurl.so.4)
endif()

target_link_libraries(prompt_arena PRIVATE
    imgui Threads::Threads
    ${CURL_LIBRARY} ${GL_LIBRARY} ${GLFW_LIBRARY} ${X11_LIBRARY}
    ${XRENDER_LIBRARY} ${XINERAMA_LIBRARY} ${XCURSOR_LIBRARY}
    dl m
)
