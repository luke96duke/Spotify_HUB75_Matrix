@echo off
setlocal
set "PLATFORMIO_LOCAL=%~dp0..\.pio\local"

if not exist "%PLATFORMIO_LOCAL%\core\platformio\__main__.py" (
    echo Project-local PlatformIO was not found under .pio\local\core. 1>&2
    exit /b 1
)

set "PYTHONPATH=%PLATFORMIO_LOCAL%\core"
set "PLATFORMIO_CORE_DIR=%PLATFORMIO_LOCAL%\pio-home"
py -m platformio %*
exit /b %ERRORLEVEL%
