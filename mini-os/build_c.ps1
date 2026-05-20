
# Build C-based OS using WSL
Write-Host "Building C-based OS..." -ForegroundColor Cyan

# Make build script executable and run it
wsl bash -c "cd /mnt/d/mini-os/mini-os && chmod +x build_c.sh && ./build_c.sh"

if ($LASTEXITCODE -eq 0) {
    Write-Host "Build successful!" -ForegroundColor Green
    Write-Host "Launching QEMU..." -ForegroundColor Cyan
    wsl bash -c "cd /mnt/d/mini-os/mini-os && qemu-system-i386 -fda floppy-c.img -rtc base=localtime"
} else {
    Write-Host "Build failed!" -ForegroundColor Red
}
