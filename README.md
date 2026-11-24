# VulKit

This project follows the [Khronos Vulkan tutorial](https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/02_Graphics_pipeline_basics/01_Shader_modules.html) and is currently at the shader modules chapter. A blank 800 × 600 GLFW window is expected while the graphics pipeline is still being implemented.

## Run in Visual Studio

1. Install Visual Studio with the v145 C++ desktop toolset, Windows SDK and vcpkg, plus LunarG Vulkan SDK 1.4.335 or newer. Restart Visual Studio after installing the SDK so it picks up `VULKAN_SDK`.
2. The project loads the vcpkg integration bundled with Visual Studio and uses `Vulkit/vcpkg_installed`. If you use a standalone vcpkg installation, set the MSBuild `VcpkgRoot` property to its location.
3. Run `.\Vulkit\compile.bat` from the repository root to compile the shaders (see below). The existing MSBuild solution does not run the CMake shader target.
4. Open `Vulkit/Vulkit.slnx`, select **Debug | x64**, and press **Ctrl+F5**. The first build restores GLFW, GLM, stb and tinyobjloader. Keep the debugger's working directory set to the project directory (`Vulkit`) so `shaders/slang.spv` resolves correctly. Close the window to exit.

## Build with CMake

From the repository root in Developer PowerShell, with CMake 3.29 or newer and vcpkg on PATH, run:

```powershell
$vcpkgRoot = Split-Path (Get-Command vcpkg.exe).Source
cmake -S Vulkit -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug
Push-Location build
.\Debug\VulKit.exe
Pop-Location
```

CMake finds `slangc` in `VULKAN_SDK` or on PATH. To choose a different compiler, pass `-DSLANGC_EXECUTABLE="/path/to/slangc"` when configuring. Building `VulKit` automatically builds the `VulKitShaders` dependency, which recompiles `Vulkit/shader.slang` when it changes and writes `build/shaders/slang.spv`. Run from the build directory because the application reads that relative path. The generated Visual Studio project also sets this debugger working directory.

To compile only the shaders after configuring:

```sh
cmake --build build --config Debug --target VulKitShaders
```

## Standalone shader compilation

The scripts can be called from any working directory. Both compile `vertMain` and `fragMain` from `Vulkit/shader.slang` into a single SPIR-V 1.4 module at `Vulkit/shaders/slang.spv`, matching the tutorial's compiler flags. They return a nonzero exit code if compilation fails.

Windows (from the repository root):

```powershell
.\Vulkit\compile.bat
```

Linux (from the repository root, after sourcing the Vulkan SDK environment or adding `slangc` to PATH):

```sh
sh ./Vulkit/compile.sh
# Alternatively: chmod +x ./Vulkit/compile.sh && ./Vulkit/compile.sh
```

The scripts use `SLANGC_EXECUTABLE` if set, then look in `VULKAN_SDK` and finally PATH. Set the override to the compiler path without embedded quotes. The shell script compiles shaders on Linux; the application source currently includes Windows-specific GLFW native headers.

Continue the shader modules chapter by implementing `createShaderModule` and the pipeline stages in `Vulkit/main.cpp`.
