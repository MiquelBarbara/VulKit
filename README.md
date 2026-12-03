# VulKit

VulKit is a C++20 graphics library built on Vulkan and GLFW. Its demo draws a textured model using the library's window, resource creation and rendering APIs.

I started VulKit by following the Khronos Vulkan Tutorial through its chapter on multisampling (MSAA). [Khronos Vulkan Tutorial](https://docs.vulkan.org/tutorial/latest/00_Introduction.html) · [Multisampling chapter](https://docs.vulkan.org/tutorial/latest/10_Multisampling.html)

After finishing that chapter, I began turning the sample application into a reusable graphics library. Classes such as `Buffer`, `Texture`, and `GraphicsPipeline` own their Vulkan resources and manage their lifetimes. `Device` creates GPU resources, `Renderer` manages frame submission and presentation, and `RenderPass` records draw commands. The goal is to give applications a higher-level graphics API backed by Vulkan.

Place the demo's OBJ model at `Vulkit/models/viking_room.obj` before configuring or running the demo.

## Run in Visual Studio

1. Install Visual Studio with the v145 C++ desktop toolset, Windows SDK and vcpkg, plus LunarG Vulkan SDK 1.4.335 or newer. Restart Visual Studio after installing the SDK so it picks up `VULKAN_SDK`.
2. The project loads the vcpkg integration bundled with Visual Studio and uses `Vulkit/vcpkg_installed`. If you use a standalone vcpkg installation, set the MSBuild `VcpkgRoot` property to its location.
3. Run `.\Vulkit\compile.bat` from the repository root to compile the shaders (see below). The existing MSBuild solution does not run the CMake shader target.
4. Open `Vulkit/Vulkit.slnx`, select **Debug | x64**, set **VulKitDemo** as the startup project and press **Ctrl+F5**. The demo builds and links the **VulKit** static library. The debugger runs from `Vulkit` so the demo can find the shader, model and texture.

## Build with CMake

From the repository root in Developer PowerShell, with CMake 3.29 or newer and vcpkg on PATH, run:

```powershell
$vcpkgRoot = Split-Path (Get-Command vcpkg.exe).Source
cmake -S Vulkit -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$vcpkgRoot/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug --target VulKitDemo
Push-Location build
.\Debug\VulKitDemo.exe
Pop-Location
```

CMake finds `slangc` in `VULKAN_SDK` or on PATH. To choose a different compiler, pass `-DSLANGC_EXECUTABLE="/path/to/slangc"` when configuring. Building `VulKitDemo` builds `VulKitShaders`, which recompiles `Vulkit/shader.slang` when it changes and writes `build/shaders/slang.spv`. CMake also copies the model and texture into the build directory. Run the demo from there so it can resolve these relative paths.

To build the static library by itself, configure with `-DVULKIT_BUILD_DEMO=OFF` and build the `VulKit` target. A parent CMake project can use `add_subdirectory()` and link to `VulKit`. The demo is disabled by default when VulKit is added as a subproject.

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

The scripts use `SLANGC_EXECUTABLE` if set, then look in `VULKAN_SDK` and finally PATH. Set the override to the compiler path without embedded quotes.
