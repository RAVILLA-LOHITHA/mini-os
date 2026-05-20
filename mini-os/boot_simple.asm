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

    ; Load kernel from disk
    mov bx, 0x1000          ; Load to 0x1000
    mov ah, 0x02            ; Read sectors
    mov al, 30              ; Read 30 sectors (15KB)
    mov ch, 0               ; Cylinder 0
    mov cl, 2               ; Start sector 2
    mov dh, 0               ; Head 0
    xor dl, dl              ; Drive 0
    int 0x13
    jc error

    ; Jump to kernel
    jmp 0x0000:0x1000

error:
    mov si, msg
.loop:
    lodsb
    test al, al
    jz .hang
    mov ah, 0x0e
    int 0x10
    jmp .loop
.hang:
    hlt
    jmp .hang

msg db "Boot error!", 0

times 510-($-$$) db 0
dw 0xAA55
