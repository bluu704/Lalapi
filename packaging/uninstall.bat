@echo off
setlocal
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
echo Removing Mintleaf Audio plug-ins and apps (your presets in Documents\Mintleaf Audio are kept)...
rmdir /s /q "%CommonProgramFiles%\VST3\Mintleaf Audio" 2>nul
rmdir /s /q "%ProgramFiles%\Mintleaf Audio" 2>nul
rmdir /s /q "%ProgramData%\Microsoft\Windows\Start Menu\Programs\Mintleaf Audio" 2>nul
echo Done.
pause
