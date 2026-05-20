# MiniOS v1.0

A minimal bootable OS in 16-bit x86 real mode, built with NASM and run on QEMU.

---

## How to Build & Run

```bash
# Assemble
nasm -f bin boot.asm   -o boot.bin
nasm -f bin kernel.asm -o kernel.bin

# Create disk image (Windows CMD)
copy /b boot.bin+kernel.bin os-image.bin

# Run (with real-time clock)
qemu-system-i386 -drive format=raw,file=os-image.bin -rtc base=localtime
```

---

## Commands

| Command       | Description                              |
|---------------|------------------------------------------|
| `hello`       | Print greeting                           |
| `time`        | Show current time (HH:MM:SS)             |
| `date`        | Show current date (DD/MM/YYYY)           |
| `clear`       | Clear the screen                         |
| `help`        | Show all commands with descriptions      |
| `about`       | OS info                                  |
| `calc N+M`    | Calculator: supports + - * /             |
| Up/Down arrow | Navigate command history (last 8 cmds)   |

### Calculator examples
```
calc 12+34    -> 46
calc 100-7    -> 93
calc 6*7      -> 42
calc 20/4     -> 5
calc 10/0     -> Error: Division by zero
```

---

## Architecture

- `boot.asm` — 512-byte bootloader at 0x7C00, loads 16 sectors via INT 13h, jumps to 0x1000
- `kernel.asm` — Kernel at 0x1000, full CLI with input buffering, command dispatch, history ring buffer

## BIOS Interrupts Used

| Interrupt | Purpose                    |
|-----------|----------------------------|
| INT 10h   | Video / character output   |
| INT 13h   | Disk read (bootloader)     |
| INT 16h   | Keyboard input             |
| INT 1Ah   | Real-time clock (time/date)|
