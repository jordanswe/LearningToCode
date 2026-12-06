@echo off
setlocal enabledelayedexpansion

rem ============================================================
rem  LearningToCode - build & launch windowed test players
rem  straight from the command line (no editor needed).
rem
rem  Menu mode      : every player opens the main menu
rem                   (use the Host / Join buttons there).
rem  Skip-menu mode : player 1 hosts TestMap on this machine,
rem                   players 2..N connect to 127.0.0.1:7777.
rem ============================================================

set "ENGINE=D:\UE_5.8"
set "PROJECT=D:\Unreal Projects\LearningToCode\LearningToCode.uproject"
set "GAME=%ENGINE%\Engine\Binaries\Win64\UnrealEditor.exe"

echo.
echo  =============================================
echo   LearningToCode  -  build ^& playtest
echo  =============================================
echo.

set "PLAYERS=2"
set /p PLAYERS="How many players? [2] (1-4): "
if "%PLAYERS%" LSS "1" set PLAYERS=1
if "%PLAYERS%" GTR "4" set PLAYERS=4

set "SKIP="
set /p SKIP="Skip the main menu? (y = player 1 hosts, others auto-join) [n]: "

echo.
echo Building (incremental - only recompiles what changed)...
call "%ENGINE%\Engine\Build\BatchFiles\Build.bat" LearningToCodeEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 (
    echo.
    echo BUILD FAILED - fix the errors above, then run this again.
    pause
    exit /b 1
)

if /i not "%SKIP%"=="y" goto :menu_mode

rem ---------------- skip-menu mode ----------------
echo.
echo Launching player 1 as HOST (TestMap?listen)...
start "Player 1 (HOST)" "%GAME%" "%PROJECT%" -game "TestMap?listen" -windowed -nosplash -ResX=900 -ResY=620 -WinX=40 -WinY=40

if "%PLAYERS%"=="1" goto :done

echo Waiting for the host to open port 7777 (up to 3 minutes)...
powershell -NoProfile -Command "$deadline=(Get-Date).AddSeconds(180); while (-not (Get-NetUDPEndpoint -LocalPort 7777 -ErrorAction SilentlyContinue) -and -not (Get-NetTCPConnection -LocalPort 7777 -State Listen -ErrorAction SilentlyContinue)) { if ((Get-Date) -gt $deadline) { exit 1 }; Start-Sleep -Milliseconds 500 }"
if errorlevel 1 echo WARNING: host is not listening yet - joiners may fail to connect.

for /L %%i in (2,1,%PLAYERS%) do (
    set /A XPOS=40+%%i*60-60
    set /A YPOS=40+%%i*60-60
    echo Launching player %%i -^> 127.0.0.1:7777 ...
    start "Player %%i" "%GAME%" "%PROJECT%" -game "127.0.0.1:7777" -windowed -nosplash -ResX=900 -ResY=620 -WinX=!XPOS! -WinY=!YPOS!
)
goto :done

rem ---------------- menu mode ----------------
:menu_mode
echo.
echo Launching %PLAYERS% player window(s), each on the main menu...
for /L %%i in (1,1,%PLAYERS%) do (
    set /A XPOS=40+%%i*60-60
    set /A YPOS=40+%%i*60-60
    start "Player %%i" "%GAME%" "%PROJECT%" -game -windowed -nosplash -ResX=900 -ResY=620 -WinX=!XPOS! -WinY=!YPOS!
)

:done
echo Done - close a window to quit that player.
echo (Logs live in: Saved\Logs\LearningToCode*.log)
endlocal
