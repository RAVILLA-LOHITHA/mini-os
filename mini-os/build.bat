@echo off
echo Building C-based OS...
echo.

REM Build the OS using WSL
wsl bash -c "cd /mnt/d/mini-os/mini-os && ./build_c.sh"

if %ERRORLEVEL% EQU 0 (
    echo.
    echo Build successful!
    echo Launching QEMU...
    echo.
    
    REM Run QEMU with local time
    wsl bash -c "cd /mnt/d/mini-os/mini-os && qemu-system-i386 -fda floppy-c.img -rtc base=localtime"
) else (
    echo.
    echo Build failed!
    pause
)
