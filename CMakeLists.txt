cmake_minimum_required(VERSION 3.16)
project(OverlayBypass)

set(CMAKE_CXX_STANDARD 17)

set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/imgui)

add_executable(OverlayBypass
    main.cpp
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

target_include_directories(OverlayBypass PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
)

target_link_libraries(OverlayBypass PRIVATE
    d3d11
    dwmapi
    dxgi
)

set_target_properties(OverlayBypass PROPERTIES
    LINK_FLAGS "/SUBSYSTEM:CONSOLE"
)

add_library(hook_dll SHARED hook_dll.cpp)
target_include_directories(hook_dll PRIVATE minhook/include)
target_link_directories(hook_dll PRIVATE minhook/lib)
target_link_libraries(hook_dll PRIVATE MinHook)

add_executable(injector injector.cpp)
set_target_properties(injector PROPERTIES LINK_FLAGS "/SUBSYSTEM:CONSOLE")
