@echo off
setlocal EnableDelayedExpansion

echo Looking for C++ compiler...

rem Check common MSVC paths
set "VCVARS="
for %%d in (
    "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
) do (
    if exist %%d set "VCVARS=%%~d"
)

if defined VCVARS (
    echo Found Visual Studio, setting up environment...
    call "%VCVARS%" >nul 2>&1
    if !ERRORLEVEL! EQU 0 (
    echo Building with MSVC...
    cl /EHsc /O2 /W3 /utf-8 /MT quickping.cpp /Fe:quickping.exe ^
        /link user32.lib gdi32.lib comctl32.lib iphlpapi.lib ws2_32.lib /SUBSYSTEM:WINDOWS
        goto :check
    )
)

rem Try MinGW
where g++ >nul 2>&1
if !ERRORLEVEL! EQU 0 (
    echo Building with MinGW...
    g++ -std=c++11 -municode -o quickping.exe quickping.cpp ^
        -luser32 -lgdi32 -lcomctl32 -liphlpapi -lws2_32 -latomic -static -O2 -mwindows
    goto :check
)

rem Try running from default PATH
where cl.exe >nul 2>&1
if !ERRORLEVEL! EQU 0 (
    echo Building with MSVC from PATH...
    cl /EHsc /O2 /W3 /utf-8 /MT quickping.cpp /Fe:quickping.exe ^
        /link user32.lib gdi32.lib comctl32.lib iphlpapi.lib ws2_32.lib /SUBSYSTEM:WINDOWS
    goto :check
)

echo No C++ compiler found.
echo Install Visual Studio Build Tools: https://visualstudio.microsoft.com/downloads/
echo Or MinGW-w64: https://www.mingw-w64.org/
exit /b 1

:check
if exist quickping.exe (
    echo.
    echo Build SUCCESS: quickping.exe
) else (
    echo.
    echo Build FAILED. Check errors above.
    exit /b 1
)
