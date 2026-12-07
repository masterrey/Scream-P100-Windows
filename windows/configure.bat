@echo off
rem Configure the Windows build. Set before running (or edit):
rem   VCVARS    path to vcvars64.bat (VS Build Tools 2022, MSVC 14.4x)
rem   CUDA_PATH CUDA 12.x toolkit (tested: 12.9)
rem   BLD       build dir (default: %~dp0..\build-win)
rem Needs cmake + ninja on PATH. Third-party llama.cpp headers at third_party\llama.cpp (pinned commit, see README-WINDOWS.md)
setlocal
set SRC=%~dp0..
if "%BLD%"=="" set BLD=%SRC%\build-win
if "%VCVARS%"=="" set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" || exit /b 1
set CUDAToolkit_ROOT=%CUDA_PATH%
set WP=%SRC:\=/%/winposix
cmake -S "%SRC%" -B "%BLD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl -DCMAKE_CUDA_COMPILER="%CUDA_PATH%\bin\nvcc.exe" -DCMAKE_CUDA_HOST_COMPILER=cl -DCMAKE_CUDA_ARCHITECTURES=60 -DSTRATA_SPLIT_ARCH=60 -DSTRATA_SPLIT_CARDS=2 -DSTRATA_SPLIT_PF_JOB=96 -DSCREAM_MODEL=q35 -DSTRATA_GGML_DIR="%SRC%\third_party\llama.cpp" -DCMAKE_CXX_FLAGS="/EHsc /I%WP% /FI%WP%/win_compat.h" -DCMAKE_CUDA_FLAGS="-I%WP% -include %WP%/win_compat.h"
