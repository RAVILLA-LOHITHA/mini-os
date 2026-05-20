[org 0x7C00]
[bits 16]

start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00
    sti

    ; Use drive 0 (floppy A) explicitly
    xor dl, dl

    ; Load kernel: sectors 2..17 (16 sectors) -> 0x0000:0x1000
    mov ax, 0x0000
    mov es, ax
    mov bx, 0x1000          ; ES:BX = destination

    mov ah, 0x02            ; BIOS: read sectors
    mov al, 16              ; read 16 sectors
    mov ch, 0x00            ; cylinder 0
    mov cl, 0x02            ; starting sector 2
    mov dh, 0x00            ; head 0
    ; dl already 0 (floppy A)
    int 0x13
    jc disk_error

    jmp 0x0000:0x1000

disk_error:
    mov si, err_msg
.print:
    lodsb
    cmp al, 0
    je .hang
    mov ah, 0x0e
    int 0x10
    jmp .print
.hang:
    hlt
    jmp .hang

err_msg  db "Disk error! Press reset.", 0

times 510-($-$$) db 0
dw 0xAA55