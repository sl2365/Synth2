@echo off
rem Builds the Windows x64 VST3 with clang-cl in build\clang-cl, runs the
rem Windows storage tests, then publishes dist\Synth2+.vst3. Installs nothing,
rem touches nothing outside the repo.
rem   build_windows.bat [--msvc] [--bench] [--no-pause]
rem clang-cl (Visual Studio's ClangCL toolset) is the compiler of the released
rem plugin (tools\prepare_win_installer.bat): its engine code is ~1.7x faster
rem than MSVC's.
rem --msvc: MSVC instead, into build\msvc (a Visual Studio
rem without the clang components; compares the two compilers' code).
rem --bench: also builds and runs the engine CPU bench (tools\bench, the
rem plugin's compiler and options): realtime factors for a few scenarios, a
rem keyboard scrub of the bundled Madame Eljay 010 patch and the "chords"
rem load (32 voices rotating), one core. Run it with and without --msvc, on
rem a quiet machine. The exe (bin\Release\synth2_bench.exe, static CRT) also
rem runs alone on another PC: synth2_bench.exe --chords [runs].
rem Needs Visual Studio 2022 or later (workload "Desktop development with
rem C++", individual components "C++ Clang Compiler for Windows" + "MSBuild
rem support for LLVM (clang-cl) toolset") and the submodules:
rem git submodule update --init --recursive
rem A build dir configured with the other compiler is reconfigured with --fresh.
rem CMake: %CMAKE% if set, else cmake on PATH, else the one bundled with Visual
rem Studio. Generator: CMake's default (the newest Visual Studio), or the
rem CMAKE_GENERATOR environment variable (CMake reads it).
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
set "NOPAUSE="
set "MSVC="
set "BENCH="
:args
if "%~1"=="" goto args_done
if /i "%~1"=="--no-pause" (set "NOPAUSE=1") else if /i "%~1"=="--msvc" (set "MSVC=1") else if /i "%~1"=="--bench" (set "BENCH=1") else (set "REASON=Unknown option %~1" & goto fail)
shift
goto args
:args_done
set "BUILD=%~dp0build\clang-cl"
if defined MSVC set "BUILD=%~dp0build\msvc"
set "DIST=%~dp0dist"
set "BUNDLE=Synth2+.vst3"
set "BUILT_BUNDLE=%BUILD%\VST3\Release\%BUNDLE%"
set "OUTPUT_BUNDLE=%DIST%\%BUNDLE%"
set "LOG=%BUILD%\build.log"
set "EXIT_CODE=1"

if defined CMAKE goto have_cmake
for /f "delims=" %%i in ('where cmake 2^>nul') do if not defined CMAKE set "CMAKE=%%i"
if defined CMAKE goto have_cmake
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "delims=" %%i in ('"%VSWHERE%" -latest -products * -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe') do if not defined CMAKE set "CMAKE=%%i"
if not defined CMAKE (set "REASON=CMake not found: install Visual Studio's C++ workload or set CMAKE" & goto fail)
:have_cmake
if not exist "third_party\vst3sdk\public.sdk\source\vst\vstaudioeffect.cpp" (set "REASON=VST3 SDK missing: git submodule update --init --recursive" & goto fail)

if not exist "%BUILD%\" mkdir "%BUILD%"
if not exist "%BUILD%\" (set "REASON=Cannot create build directory" & goto fail)
>"%LOG%" echo Synth2+ Windows VST3 build log
set "ARCH=-A x64"
if defined CMAKE_GENERATOR set "ARCH="
set "TOOLSET=-T ClangCL"
set "COMPILER=clang-cl"
if defined MSVC (set "TOOLSET=" & set "COMPILER=MSVC")
set "FRESH="
if not exist "%BUILD%\CMakeCache.txt" goto fresh_done
set "CACHED_CLANG="
findstr /c:"CMAKE_GENERATOR_TOOLSET:INTERNAL=ClangCL" "%BUILD%\CMakeCache.txt" >nul && set "CACHED_CLANG=1"
if defined MSVC if defined CACHED_CLANG set "FRESH=--fresh"
if not defined MSVC if not defined CACHED_CLANG set "FRESH=--fresh"
:fresh_done

echo [1/4] Configuring (%COMPILER%, %CMAKE%)...
"%CMAKE%" %FRESH% -S "%~dp0Windows_Build" -B "%BUILD%" %ARCH% %TOOLSET% -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >>"%LOG%" 2>&1
if not errorlevel 1 goto configured
set "REASON=CMake configuration failed"
if defined TOOLSET set "REASON=CMake configuration failed (clang-cl needs Visual Studio's components C++ Clang Compiler for Windows + MSBuild support for LLVM; --msvc builds without them)"
goto fail
:configured

echo [2/4] Building Synth2+.vst3...
"%CMAKE%" --build "%BUILD%" --config Release --target OxoSynth2VST3 synth2_storage_tests --parallel >>"%LOG%" 2>&1
if errorlevel 1 (set "REASON=Build failed" & goto fail)

echo [3/4] Storage tests...
set "TESTS=%BUILD%\bin\Release\synth2_storage_tests.exe"
if not exist "%TESTS%" (set "REASON=Storage tests not built" & goto fail)
"%TESTS%" >>"%LOG%" 2>&1
if errorlevel 1 (set "REASON=Storage tests failed" & goto fail)

if not defined BENCH goto built
echo [bench] Building and running the engine CPU bench...
"%CMAKE%" --build "%BUILD%" --config Release --target synth2_bench --parallel >>"%LOG%" 2>&1
if errorlevel 1 (set "REASON=Bench build failed" & goto fail)
set "BENCHEXE=%BUILD%\bin\Release\synth2_bench.exe"
if not exist "%BENCHEXE%" (set "REASON=Bench not built" & goto fail)
"%BENCHEXE%"
"%BENCHEXE%" "%~dp0Shared\Resources\Synth2 Starter Banks\Madame Eljay\010.sy1"
"%BENCHEXE%" --chords 3

:built
rem Publish only after compilation and storage tests have succeeded. Keep the
rem SDK's working bundle and all debug symbols/intermediate files in build.
rem Do not delete dist or any existing portable Synth2_Data folder.
echo [4/4] Publishing %BUNDLE%...
if not exist "%BUILT_BUNDLE%\Contents\x86_64-win\%BUNDLE%" (set "REASON=Compiled VST3 binary not found" & goto fail)
if not exist "%DIST%\" mkdir "%DIST%"
if not exist "%DIST%\" (set "REASON=Cannot create dist directory" & goto fail)
rem Copy the full bundle, including resources. Force an update of same-time
rem files; exclude portable data and development-only files. No purge.
robocopy "%BUILT_BUNDLE%" "%OUTPUT_BUNDLE%" /E /IS /IT /R:2 /W:1 /XD Synth2_Data /XF .DS_Store *.pdb /NFL /NDL /NJH /NJS /NP >>"%LOG%" 2>&1
if errorlevel 8 (set "REASON=Publishing the VST3 bundle failed (close any DAW using it)" & goto fail)
if not exist "%OUTPUT_BUNDLE%\Contents\x86_64-win\%BUNDLE%" (set "REASON=Published VST3 binary not found" & goto fail)
echo.
echo [PASS] Built "%OUTPUT_BUNDLE%" (not installed).
echo        Build log: "%LOG%"
set "EXIT_CODE=0"
goto done

:fail
echo.
echo [FAIL] %REASON%
if exist "%LOG%" echo        Details: %LOG%
:done
popd
if not defined NOPAUSE pause
exit /b %EXIT_CODE%
