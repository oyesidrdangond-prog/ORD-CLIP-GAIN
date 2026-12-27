@echo off
rem Requisitos: Visual Studio 2022 (Desarrollo para escritorio con C++), CMake y Git.
cd /d "%~dp0"
cmake -S . -B build -A x64 || goto :error
cmake --build build --config Release --parallel || goto :error
ctest --test-dir build -C Release --output-on-failure || goto :error
echo.
echo LISTO. Copia la carpeta "ORD CLIP GAIN.vst3" de:
echo   build\OrdClipGain_artefacts\Release\VST3
echo a:
echo   C:\Program Files\Common Files\VST3
pause
exit /b 0
:error
echo Hubo un error. Copia el mensaje de arriba.
pause
exit /b 1
