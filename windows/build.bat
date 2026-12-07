@echo off
setlocal
set SRC=%~dp0..
if "%BLD%"=="" set BLD=%SRC%\build-win
if "%VCVARS%"=="" set VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat
call "%VCVARS%" || exit /b 1
set PATH=%CUDA_PATH%\bin;%PATH%
cmake --build "%BLD%" --target strata-split-2 -j 8
rem copy cudart64_12.dll, cublas64_12.dll, cublasLt64_12.dll from %CUDA_PATH%\bin next to %BLD%\split\strata-split-2.exe
