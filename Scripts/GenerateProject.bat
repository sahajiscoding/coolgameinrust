@echo off
setlocal
cd /d "%~dp0.."

if not defined UE_ROOT set UE_ROOT=C:\Program Files\Epic Games\UE_5.4
set "EDITOR_CMD=%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

if not exist "%EDITOR_CMD%" (
    echo.
    echo Unreal Editor commandlet not found at:
    echo   %EDITOR_CMD%
    echo.
    echo Install Unreal Engine 5.4 from Epic Launcher, or set UE_ROOT to your engine folder, e.g.:
    echo   set UE_ROOT=D:\UE_5.4
    echo Then run this script again.
    echo.
    echo ALTERNATIVE (no command line): open NeonVelocity.uproject in the editor, then
    echo in Python console run:  exec(open(r"Scripts/GenerateNeonCity.py").read())
    echo.
    pause
    exit /b 1
)

echo Generating NEON VELOCITY content with: %EDITOR_CMD%
"%EDITOR_CMD%" "%CD%\NeonVelocity.uproject" -run=pythonscript -script="%CD%\Scripts\GenerateNeonCity.py" -unattended -nopause -nosplash

echo.
echo Done. If the log above says DONE, open NeonVelocity.uproject and press Play.
pause
