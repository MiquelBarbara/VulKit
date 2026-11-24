# VulKit

Start with the [Khronos development environment chapter](https://docs.vulkan.org/tutorial/latest/02_Build_and_development_environment.html). This Windows x64 starter opens an 800 × 600 GLFW window and queries the Vulkan loader. A blank window is expected at this stage.

## Run in Visual Studio

1. Install Visual Studio with the v145 C++ desktop toolset, Windows SDK and vcpkg, plus LunarG Vulkan SDK 1.4.335 or newer. Restart Visual Studio after installing the SDK so it picks up `VULKAN_SDK`.
2. The project loads the vcpkg integration bundled with Visual Studio and uses `Vulkit/vcpkg_installed`. If you use a standalone vcpkg installation, set the MSBuild `VcpkgRoot` property to its location.
3. Open `Vulkit/Vulkit.slnx`, select **Debug | x64**, and press **Ctrl+F5**. The first build restores GLFW, GLM, stb and tinyobjloader. The console prints the number of available Vulkan instance extensions. Close the window to exit.

## Build with CMake

From the repository root in Developer PowerShell, with CMake 3.29 or newer and vcpkg on PATH, run:

```powershell
$vcpkgRoot = Split-Path (Get-Command vcpkg.exe).Source
cmake -S Vulkit -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug
.\build\Debug\VulKit.exe
```

## First exercise

Run `& "$env:VULKAN_SDK\Bin\vkcube.exe"` to see the SDK render a cube. Then open `Vulkit/main.cpp`, change the window title, and rebuild. Continue with the tutorial’s **Drawing a triangle → Setup → Base code** chapter to start organizing the application and creating a Vulkan instance.
