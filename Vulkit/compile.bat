@echo off
setlocal

rem An explicit override takes priority over the Vulkan SDK and PATH.
set "SLANGC=%SLANGC_EXECUTABLE%"
if defined SLANGC goto compile
if defined VULKAN_SDK if exist "%VULKAN_SDK%\Bin\slangc.exe" set "SLANGC=%VULKAN_SDK%\Bin\slangc.exe"
if defined SLANGC goto compile
for %%I in (slangc.exe) do set "SLANGC=%%~$PATH:I"
if defined SLANGC goto compile

echo Error: slangc.exe was not found. Install the Vulkan SDK, add slangc to PATH, or set SLANGC_EXECUTABLE. 1>&2
exit /b 1

:compile
rem Resolve paths relative to this script, even when called from another folder.
set "OUTPUT_DIR=%~dp0shaders"
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"
if not exist "%OUTPUT_DIR%" exit /b 1

"%SLANGC%" "%~dp0shader.slang" -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "%OUTPUT_DIR%\slang.spv"
exit /b %ERRORLEVEL%
