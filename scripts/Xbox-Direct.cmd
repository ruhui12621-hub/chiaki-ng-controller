@echo off
setlocal
cd /d "%~dp0"
set "CHIAKI_XBOX_DIRECT=1"
set "CHIAKI_CONTROLLER_EXE=%~dp0chiaki.exe"
if not exist "%CHIAKI_CONTROLLER_EXE%" exit /b 1
for %%p in (PadForge.exe PadForgeTest.exe chiaki.exe obs64.exe) do (
  tasklist /fi "imagename eq %%p" /nh | findstr /i /l "%%p" >nul && (
    echo Please exit %%p first. No application was stopped.
    pause
    exit /b 2
  )
)
if exist "%~dp0..\OBS\bin\64bit\obs64.exe" (
  start "" /d "%~dp0..\OBS\bin\64bit" "%~dp0..\OBS\bin\64bit\obs64.exe"
) else (
  start "" "%CHIAKI_CONTROLLER_EXE%" --controller-only --xbox-direct
)
endlocal
