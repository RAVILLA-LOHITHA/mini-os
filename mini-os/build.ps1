# Build and run MiniOS using WSL
Write-Host "Building MiniOS..." -ForegroundColor Cyan

# Build the OS
wsl bash -c "cd /mnt/d/mini-os/mini-os && nasm -f bin boot.asm -o boot.bin && nasm -f bin kernel.asm -o kernel.bin && cat boot.bin kernel.bin > os-image.bin"

if ($LASTEXITCODE -eq 0) {
    Write-Host "Build successful!" -ForegroundColor Green
    
    # Create floppy image
    Write-Host "Creating floppy disk image..." -ForegroundColor Cyan
    wsl bash -c "cd /mnt/d/mini-os/mini-os && dd if=/dev/zero of=floppy.img bs=512 count=2880 2>/dev/null && dd if=os-image.bin of=floppy.img conv=notrunc 2>/dev/null"
    
    Write-Host "Launching QEMU..." -ForegroundColor Cyan
    wsl bash -c "cd /mnt/d/mini-os/mini-os && qemu-system-i386 -drive format=raw,file=floppy.img,if=floppy -rtc base=localtime"
} else {
    Write-Host "Build failed!" -ForegroundColor Red
}
