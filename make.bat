@echo off
SETLOCAL EnableDelayedExpansion

echo :                                           
echo  ░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░░
echo  ░░░  ░░░░  ░░      ░░  ░░░░  ░        ░░░░
echo  ▒▒▒   ▒▒   ▒  ▒▒▒▒  ▒  ▒▒▒  ▒▒  ▒▒▒▒▒▒▒▒▒▒
echo  ▓▓▓        ▓  ▓▓▓▓  ▓     ▓▓▓▓      ▓▓▓▓▓▓
echo  ███  █  █  █        █  ███  ██  ██████████
echo  ███  ████  █  ████  █  ████  █        ████
echo  ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀                                 
echo  ▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀                                           
echo  VSVC2022 C++ CROSS ARCH BUILD BATCH SCRIPT 
echo  Author tgko@gaonpf.com 
echo  2025                                         
echo :                                            

:: 파라미터
::
:: 86: x86 아키텍쳐로 빌드
:: release: 배포용 릴리즈용 빌드
:: static: static 빌드

SET SRC_DAEMON=src\common.cpp src\toast_manager.cpp src\toast_window.cpp src\daemon.cpp
SET SRC_CLI=src\common.cpp src\cli.cpp

SET PLATFORM=x64
SET BUILD_TYPE=debug
SET BUILD_STATIC=0
SET VCPKG_ROOT=C:\vcpkg
SET WIN_SDK_INCLUDE=C:\Program Files (x86)\Windows Kits\10\Include\10.0.22621.0\um
SET VSVC_DEV_CONSOLE=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build
SET BUILD_TARGET=both
SET VCPKG_ARCH=windows
SET LINK_FLAGS=user32.lib gdi32.lib gdiplus.lib advapi32.lib shell32.lib Shlwapi.lib

FOR %%A IN (%*) DO (
  IF "%%A"=="86" OR "%%A"=="x86" SET PLATFORM=x86
  IF "%%A"=="cli" SET SET BUILD_TARGET=cli
  IF "%%A"=="daemon" SET BUILD_TARGET=daemon
  IF "%%A"=="release" SET BUILD_TYPE=release
  IF "%%A"=="static" SET BUILD_STATIC=1
)

SET VCPKG_ARCH=!PLATFORM!-windows

IF "!BUILD_STATIC!"=="1" SET VCPKG_ARCH=!PLATFORM!-static
call "!VSVC_DEV_CONSOLE!\vcvars64.bat" > nul 2>&1 & if not "!PLATFORM!"=="x64" call "!VSVC_DEV_CONSOLE!\vcvars32.bat" > nul 2>&1

IF NOT EXIST build mkdir build
IF NOT EXIST build\!PLATFORM! mkdir build\!PLATFORM!
IF NOT EXIST build\obj\!PLATFORM! mkdir build\obj\!PLATFORM!
IF NOT EXIST build\etc\!PLATFORM! mkdir build\etc\!PLATFORM!

SET OUTPUT_DIR=build
SET OBJ_OUTPUT_DIR=build\obj\!PLATFORM!
SET ETC_OUTPUT_DIR=build\obj\!PLATFORM!

SET INCLUDE_DIR=!VCPKG_ROOT!\installed\!VCPKG_ARCH!\include;!WIN_SDK_INCLUDE!
SET COMMON_FLAGS=/std:c++17 /W4 /EHsc /MP /Iinclude /I"!INCLUDE_DIR!" /DWIN32 /D_WINDOWS /DUNICODE /D_UNICODE
IF "!BUILD_STATIC!"=="1" SET STATIC_FLAG=/DSTATIC_BUILD

IF "!BUILD_TYPE!"=="debug" (
  SET BUILD_FLAGS=!COMMON_FLAGS! /Od /Zi /MTd /D_DEBUG !STATIC_FLAG!
) ELSE (
  SET BUILD_FLAGS=!COMMON_FLAGS! /O2 /GL /MT /DNDEBUG !STATIC_FLAG!
)

IF "!BUILD_STATIC!"=="1" SET LINK_FLAGS=!LINK_FLAGS! /NODEFAULTLIB:MSVCRT /NODEFAULTLIB:MSVCRTD /NODEFAULTLIB:MSVCPRT /NODEFAULTLIB:MSVCPRTD

echo :
echo ----------
echo [INFO] ARCH: !PLATFORM!
echo [INFO] TARGET: !BUILD_TYPE!

IF "!BUILD_TARGET!"=="daemon" SET BUILD_DAEMON=1
IF "!BUILD_TARGET!"=="both" SET BUILD_DAEMON=1

IF "!BUILD_DAEMON!"=="1" (
  set EXE_NAME=toast-daemon
  if "!BUILD_TYPE!"=="debug" set EXE_NAME=!EXE_NAME!-debug
  if "!PLATFORM!"=="x86" set EXE_NAME=!EXE_NAME!-x86
  
  echo :
  echo [BUILD] !EXE_NAME!
  cl.exe !BUILD_FLAGS! /Fo!OBJ_OUTPUT_DIR!\ /Fd!ETC_OUTPUT_DIR!\!EXE_NAME!.pdb !SRC_DAEMON! /I. /Iinclude /Ic:\vcpkg\installed\x64-windows\include /I"!WIN_SDK_INCLUDE!" /link !LINK_FLAGS! /OUT:!OUTPUT_DIR!\!EXE_NAME!.exe /PDB:!ETC_OUTPUT_DIR!\!EXE_NAME!.pdb /ILK:!ETC_OUTPUT_DIR!\!EXE_NAME!.ilk

  IF %ERRORLEVEL% NEQ 0 (
    echo :
    echo ----------
    echo [ERROR] BUILD FAILED: !EXE_NAME!
    exit /b %ERRORLEVEL%
  )
)

IF "!BUILD_TARGET!"=="daemon" SET BUILD_CLI=1
IF "!BUILD_TARGET!"=="both" SET BUILD_CLI=1

IF "!BUILD_CLI!"=="1" (
  
  set EXE_NAME=toast-cli
  if "!BUILD_TYPE!"=="debug" set EXE_NAME=!EXE_NAME!-debug
  if "!PLATFORM!"=="x86" set EXE_NAME=!EXE_NAME!-x86

  echo :
  echo ----------
  echo [BUILD] !EXE_NAME!
  cl.exe !BUILD_FLAGS! /Fo!OBJ_OUTPUT_DIR!\ /Fd!ETC_OUTPUT_DIR!\!EXE_NAME!.pdb !SRC_CLI! /I. /Iinclude /Ic:\vcpkg\installed\x64-windows\include /I"!WIN_SDK_INCLUDE!" /link !LINK_FLAGS! /OUT:!OUTPUT_DIR!\!EXE_NAME!.exe /PDB:!ETC_OUTPUT_DIR!\!EXE_NAME!.pdb /ILK:!ETC_OUTPUT_DIR!\!EXE_NAME!.ilk

  IF %ERRORLEVEL% NEQ 0 (
    echo :
    echo ----------
    echo [ERROR] BUILD FAILED: !EXE_NAME!
    exit /b %ERRORLEVEL%
  )
)

echo :
echo ----------
echo [SUCCESS] BUILD SUCCESSED
echo [INFO] OUTPUT: !OUTPUT_DIR!
ENDLOCAL