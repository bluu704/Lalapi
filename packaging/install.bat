@echo off
setlocal
rem Mintleaf Audio - installer (VST3 + standalone apps)
rem Needs administrator rights for the standard VST3 folder; asks for them automatically.

fltmc >nul 2>&1
if %errorlevel% neq 0 (
    if "%~1"=="elevated" (
        echo Administrator rights are required. Right-click this file and choose "Run as administrator".
        pause
        exit /b 1
    )
    echo Requesting administrator rights...
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -ArgumentList 'elevated' -Verb RunAs"
    exit /b
)

set "SRC=%~dp0"
set "VST3DIR=%CommonProgramFiles%\VST3\Mintleaf Audio"
set "APPDIR=%ProgramFiles%\Mintleaf Audio"
set "MENU=%ProgramData%\Microsoft\Windows\Start Menu\Programs\Mintleaf Audio"

echo.
echo Installing VST3 plug-ins to:
echo   %VST3DIR%
if not exist "%VST3DIR%" mkdir "%VST3DIR%"
for /d %%D in ("%SRC%VST3\*.vst3") do (
    echo   - %%~nxD
    if exist "%VST3DIR%\%%~nxD" rmdir /s /q "%VST3DIR%\%%~nxD"
    xcopy /e /i /q /y "%%D" "%VST3DIR%\%%~nxD" >nul
)

echo.
echo Installing standalone apps to:
echo   %APPDIR%
if not exist "%APPDIR%" mkdir "%APPDIR%"
copy /y "%SRC%Standalone\*.exe" "%APPDIR%\" >nul
copy /y "%SRC%README_KO.txt" "%APPDIR%\" >nul

echo.
echo Creating Start menu shortcuts...
if not exist "%MENU%" mkdir "%MENU%"
for %%F in ("%APPDIR%\*.exe") do (
    powershell -NoProfile -Command "$s=(New-Object -ComObject WScript.Shell).CreateShortcut('%MENU%\%%~nF.lnk'); $s.TargetPath='%%F'; $s.WorkingDirectory='%APPDIR%'; $s.Save()"
)

echo.
echo Done. Rescan plug-ins in your DAW (VST3).
echo Standalone apps: Start menu ^> Mintleaf Audio
pause
