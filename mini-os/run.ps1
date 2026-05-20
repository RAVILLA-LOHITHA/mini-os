# Run MiniOS (without rebuilding)
Write-Host "Launching QEMU..." -ForegroundColor Cyan
wsl bash -c "cd /mnt/d/mini-os/mini-os && qemu-system-i386 -drive format=raw,file=floppy.img,if=floppy -rtc base=localtime"
