[org 0x7C00]
[bits 16]

KERNEL_OFFSET equ 0x1000

start:
    ; Set up segments
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    
    ; Load kernel from disk
    mov bx, KERNEL_OFFSET
    mov dh, 32              ; Load 32 sectors (16KB)
    mov dl, 0               ; Drive 0
    call load_kernel
    
    ; Switch to protected mode
    cli
    lgdt [gdt_descriptor]
    
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    
    jmp CODE_SEG:init_pm

load_kernel:
    pusha
    push dx
    
    mov ah, 0x02            ; BIOS read sector
    mov al, dh              ; Number of sectors
    mov ch, 0x00            ; Cylinder 0
    mov cl, 0x02            ; Start from sector 2
    mov dh, 0x00            ; Head 0
    xor dl, dl              ; Drive 0 (floppy)
    
    int 0x13
    jc disk_error
    
    pop dx
    popa
    ret

disk_error:
    mov si, disk_error_msg
    call print_string
    jmp $

print_string:
    lodsb
    cmp al, 0
    je .done
    mov ah, 0x0e
    int 0x10
    jmp print_string
.done:
    ret

disk_error_msg db "Disk read error!", 0

; GDT
gdt_start:
    dq 0x0                  ; Null descriptor

gdt_code:
    dw 0xFFFF               ; Limit
    dw 0x0                  ; Base (low)
    db 0x0                  ; Base (middle)
    db 10011010b            ; Access
    db 11001111b            ; Flags + Limit (high)
    db 0x0                  ; Base (high)

gdt_data:
    dw 0xFFFF
    dw 0x0
    db 0x0
    db 10010010b
    db 11001111b
    db 0x0

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dd gdt_start

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

[bits 32]
init_pm:
    mov ax, DATA_SEG
    mov ds, ax
    mov ss, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    mov ebp, 0x90000
    mov esp, ebp
    
    call KERNEL_OFFSET
    
    jmp $

times 510-($-$$) db 0
dw 0xAA55
