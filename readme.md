# imgui-capture-bypass
created for testing purposes
https://www.unknowncheats.me/forum/alternative-online-mods/746645-nvidia-streamproof.html

## Setup

1. clone ocornut/imgui
2. download and extract minhook lib: https://github.com/TsudaKageyu/minhook/releases




   your folder structure should look like:
   
   ```
   imgui-capture-bypass/
   ├── main.cpp
   ├── injector.cpp
   ├── hook_dll.cpp
   ├── CMakeLists.txt
   └── imgui/
       ├── imgui.h
       ├── imgui.cpp
       └── backends/
           ├── imgui_impl_win32.h
           ├── imgui_impl_win32.cpp
           ├── imgui_impl_dx11.h
           └── imgui_impl_dx11.cpp
   └── minhook/
       └── include/
           └── MinHook.h
       └── lib/
           └── MinHook.lib
   ```

3. build:
   ```
   mkdir build && cd build
   cmake .. -G "Visual Studio 17 2022" -A x64
   cmake --build . --config Release
   ```
