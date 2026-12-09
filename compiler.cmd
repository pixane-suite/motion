@echo off
rem Compile Pixane Motion dans le dossier « build » (compilateur Microsoft + Ninja).
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist "%~dp0build\build.ninja" (
    cmake -S "%~dp0." -B "%~dp0build" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo || exit /b 2
)
cmake --build "%~dp0build" || exit /b 3
echo Compilation OK : "%~dp0build\Pixane Motion.exe"
