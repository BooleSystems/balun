@echo off
rem SPDX-License-Identifier: GPL-3.0-or-later
rem balun-app NAME [ARGS...]: runs one of the BooleOS programs that come with
rem Balun (booleos\ramfs.img next to this file: Raster, the shell, edit ...),
rem with balun's default disk, %USERPROFILE%\BooleOS (or BALUN_DISK). The
rem Start menu shortcuts (Scoop) run it. The Linux one is desktop/balun-app.
setlocal
set "here=%~dp0"
if "%~1"=="" (
    echo usage: balun-app NAME [ARGS...]   ^(raster, shell, edit, cat, ...^) 1>&2
    exit /b 2
)
if not exist "%here%booleos\ramfs.img" (
    echo balun-app: no BooleOS programs in %here%booleos ^(ramfs.img^) 1>&2
    exit /b 1
)
"%here%balun.exe" --ramfs "%here%booleos\ramfs.img" --disk "%disk%" %*
exit /b %ERRORLEVEL%
