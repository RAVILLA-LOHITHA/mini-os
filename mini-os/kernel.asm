[org 0x1000]
[bits 16]

BUFFER_SIZE  equ 64
HISTORY_SIZE equ 8
HISTORY_LEN  equ 64

; ============================================================
; ENTRY POINT
; ============================================================
kernel_start:
    cli
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x9000
    sti

    call clear_screen
    mov si, banner_msg
    call print_string
    call new_line
    call print_prompt
    jmp main_loop

; ============================================================
; MAIN INPUT LOOP
; ============================================================
main_loop:
    mov ah, 0x00
    int 0x16                ; AH=scancode  AL=ascii

    cmp al, 13
    je  process_command
    cmp al, 8
    je  handle_backspace
    cmp al, 0
    je  handle_extended

    cmp al, 32
    jb  main_loop
    cmp al, 126
    ja  main_loop

    mov cl, [buf_index]
    cmp cl, BUFFER_SIZE - 1
    jae main_loop

    mov ah, 0x0e
    int 0x10

    xor ch, ch
    mov bx, input_buf
    mov si, cx
    mov [bx + si], al
    inc byte [buf_index]
    jmp main_loop

; ============================================================
handle_backspace:
    cmp byte [buf_index], 0
    je  main_loop
    dec byte [buf_index]
    mov ah, 0x0e
    mov al, 8
    int 0x10
    mov al, ' '
    int 0x10
    mov al, 8
    int 0x10
    jmp main_loop

; ============================================================
handle_extended:
    cmp ah, 0x48
    je  history_up
    cmp ah, 0x50
    je  history_down
    jmp main_loop

; ============================================================
; COMMAND HISTORY  (ring buffer, up/down arrows)
; ============================================================
history_up:
    mov al, [history_pos]
    mov bl, [history_count]
    cmp al, bl
    jae main_loop
    inc byte [history_pos]
    call load_history_entry
    jmp main_loop

history_down:
    cmp byte [history_pos], 0
    je  main_loop
    dec byte [history_pos]
    cmp byte [history_pos], 0
    je  .clear_line
    call load_history_entry
    jmp main_loop
.clear_line:
    call erase_input
    mov byte [buf_index], 0
    jmp main_loop

load_history_entry:
    call erase_input
    ; slot = (history_head - history_pos + HISTORY_SIZE) % HISTORY_SIZE
    mov al, [history_head]
    mov bl, [history_pos]
    sub al, bl
    add al, HISTORY_SIZE
    xor ah, ah
    mov bl, HISTORY_SIZE
    div bl                  ; AH = slot index
    mov bl, ah
    xor bh, bh
    mov ax, HISTORY_LEN
    mul bx
    mov si, history_buf
    add si, ax
    mov di, input_buf
    mov cx, HISTORY_LEN
.cp:
    mov al, [si]
    mov [di], al
    cmp al, 0
    je  .done
    inc si
    inc di
    loop .cp
.done:
    mov si, input_buf
    xor cx, cx
.len:
    cmp byte [si], 0
    je  .lend
    inc si
    inc cx
    jmp .len
.lend:
    mov [buf_index], cl
    mov si, input_buf
    call print_string
    ret

erase_input:
    mov cl, [buf_index]
    xor ch, ch
    test cx, cx
    jz  .done
.b: mov ah, 0x0e
    mov al, 8
    int 0x10
    loop .b
    mov cl, [buf_index]
    xor ch, ch
.s: mov ah, 0x0e
    mov al, ' '
    int 0x10
    loop .s
    mov cl, [buf_index]
    xor ch, ch
.b2:mov ah, 0x0e
    mov al, 8
    int 0x10
    loop .b2
.done:
    ret

; ============================================================
; PROCESS COMMAND
; ============================================================
process_command:
    call new_line
    mov cl, [buf_index]
    xor ch, ch
    mov bx, input_buf
    mov si, cx
    mov byte [bx + si], 0

    cmp byte [buf_index], 0
    je  reset_prompt

    call save_history
    mov byte [history_pos], 0

    mov si, input_buf
    mov di, cmd_calc
    call startswith
    cmp ax, 1
    je  do_calc

    mov si, input_buf
    mov di, cmd_hello
    call strcmp
    cmp ax, 1
    je  do_hello

    mov si, input_buf
    mov di, cmd_time
    call strcmp
    cmp ax, 1
    je  do_time

    mov si, input_buf
    mov di, cmd_date
    call strcmp
    cmp ax, 1
    je  do_date

    mov si, input_buf
    mov di, cmd_clear
    call strcmp
    cmp ax, 1
    je  do_clear

    mov si, input_buf
    mov di, cmd_help
    call strcmp
    cmp ax, 1
    je  do_help

    mov si, input_buf
    mov di, cmd_about
    call strcmp
    cmp ax, 1
    je  do_about

    mov si, unknown_msg
    call print_string
    call new_line
    jmp reset_prompt

; ============================================================
save_history:
    mov al, [history_head]
    xor ah, ah
    mov bl, HISTORY_LEN
    mul bl
    mov di, history_buf
    add di, ax
    mov si, input_buf
    mov cx, HISTORY_LEN
.cp:
    mov al, [si]
    mov [di], al
    cmp al, 0
    je  .done
    inc si
    inc di
    loop .cp
.done:
    mov al, [history_head]
    inc al
    xor ah, ah
    mov bl, HISTORY_SIZE
    div bl
    mov [history_head], ah
    mov al, [history_count]
    cmp al, HISTORY_SIZE
    jae .ni
    inc byte [history_count]
.ni:ret

; ============================================================
; COMMANDS
; ============================================================
do_hello:
    mov si, hello_msg
    call print_string
    call new_line
    jmp reset_prompt

do_time:
    call get_time
    call new_line
    jmp reset_prompt

do_date:
    call get_date
    call new_line
    jmp reset_prompt

do_clear:
    call clear_screen
    mov si, banner_msg
    call print_string
    call new_line
    call print_prompt
    jmp main_loop

do_help:
    call new_line
    mov si, help_msg
    call print_string
    jmp reset_prompt

do_about:
    call new_line
    mov si, about_msg
    call print_string
    jmp reset_prompt

; ============================================================
; CALCULATOR
; ============================================================
do_calc:
    mov si, input_buf
    add si, 5               ; skip "calc "
    cmp byte [si], 0
    je  .bad

    call parse_number
    cmp ax, 0xFFFF
    je  .bad
    mov [calc_a], ax

    mov al, [si]
    cmp al, 0
    je  .bad
    mov [calc_op], al
    inc si

    call parse_number
    cmp ax, 0xFFFF
    je  .bad
    mov [calc_b], ax

    cmp byte [si], 0
    jne .bad

    mov ax, [calc_a]
    mov bx, [calc_b]
    mov cl, [calc_op]

    cmp cl, '+'
    je  .add
    cmp cl, '-'
    je  .sub
    cmp cl, '*'
    je  .mul
    cmp cl, '/'
    je  .div
    jmp .bad

.add: add ax, bx
    jmp .show
.sub: sub ax, bx
    jmp .show
.mul: mul bx
    jmp .show
.div:
    test bx, bx
    jz  .divz
    xor dx, dx
    div bx
    jmp .show
.divz:
    mov si, div_zero_msg
    call print_string
    call new_line
    jmp reset_prompt
.bad:
    mov si, calc_err_msg
    call print_string
    call new_line
    jmp reset_prompt
.show:
    call print_uint16
    call new_line
    jmp reset_prompt

; ============================================================
; PARSE NUMBER  SI -> AX, SI advanced past digits
; Returns 0xFFFF on no digits found
; ============================================================
parse_number:
    xor ax, ax
    xor cx, cx
.lp:
    mov bl, [si]
    cmp bl, '0'
    jb  .done
    cmp bl, '9'
    ja  .done
    sub bl, '0'
    push bx
    mov bx, 10
    mul bx
    pop bx
    xor bh, bh
    add ax, bx
    inc si
    inc cx
    jmp .lp
.done:
    test cx, cx
    jnz .ok
    mov ax, 0xFFFF
.ok:ret

; ============================================================
; PRINT UINT16 (AX) via teletype
; ============================================================
print_uint16:
    push ax
    push bx
    push cx
    push dx
    mov bx, 10
    xor cx, cx
    test ax, ax
    jnz .div
    push ax
    inc cx
    jmp .pr
.div:
    test ax, ax
    jz  .pr
    xor dx, dx
    div bx
    push dx
    inc cx
    jmp .div
.pr:
    pop dx
    add dl, '0'
    mov ah, 0x0e
    mov al, dl
    int 0x10
    loop .pr
    pop dx
    pop cx
    pop bx
    pop ax
    ret

; ============================================================
; TIME / DATE  via INT 1Ah
; ============================================================
get_time:
    mov ah, 0x02
    int 0x1A
    mov si, time_prefix
    call print_string
    mov al, ch
    call print_bcd
    mov ah, 0x0e
    mov al, ':'
    int 0x10
    mov al, cl
    call print_bcd
    mov ah, 0x0e
    mov al, ':'
    int 0x10
    mov al, dh
    call print_bcd
    ret

get_date:
    mov ah, 0x04
    int 0x1A
    mov si, date_prefix
    call print_string
    mov al, dl
    call print_bcd
    mov ah, 0x0e
    mov al, '/'
    int 0x10
    mov al, dh
    call print_bcd
    mov ah, 0x0e
    mov al, '/'
    int 0x10
    mov al, ch
    call print_bcd
    mov al, cl
    call print_bcd
    ret

print_bcd:
    push ax
    mov bl, al
    shr al, 4
    add al, '0'
    mov ah, 0x0e
    int 0x10
    mov al, bl
    and al, 0x0F
    add al, '0'
    mov ah, 0x0e
    int 0x10
    pop ax
    ret

; ============================================================
; STRING UTILITIES
; ============================================================
strcmp:
    push si
    push di
.lp:
    mov al, [si]
    mov bl, [di]
    cmp al, bl
    jne .no
    cmp al, 0
    je  .yes
    inc si
    inc di
    jmp .lp
.yes:
    mov ax, 1
    jmp .done
.no:
    mov ax, 0
.done:
    pop di
    pop si
    ret

startswith:
    push si
    push di
.lp:
    mov al, [di]
    cmp al, 0
    je  .yes
    cmp al, [si]
    jne .no
    inc si
    inc di
    jmp .lp
.yes:
    mov ax, 1
    jmp .done
.no:
    mov ax, 0
.done:
    pop di
    pop si
    ret

print_string:
    push ax
    push si
.nx:
    lodsb
    cmp al, 0
    je  .done
    mov ah, 0x0e
    int 0x10
    jmp .nx
.done:
    pop si
    pop ax
    ret

new_line:
    push ax
    mov ah, 0x0e
    mov al, 13
    int 0x10
    mov al, 10
    int 0x10
    pop ax
    ret

print_prompt:
    mov si, prompt
    call print_string
    ret

clear_screen:
    mov ah, 0x00
    mov al, 0x03
    int 0x10
    ret

reset_prompt:
    mov cx, BUFFER_SIZE
    mov di, input_buf
.cl:
    mov byte [di], 0
    inc di
    loop .cl
    mov byte [buf_index], 0
    call print_prompt
    jmp main_loop

; ============================================================
; DATA
; ============================================================
prompt       db "MiniOS> ", 0

cmd_hello    db "hello", 0
cmd_time     db "time", 0
cmd_date     db "date", 0
cmd_clear    db "clear", 0
cmd_help     db "help", 0
cmd_about    db "about", 0
cmd_calc     db "calc ", 0

banner_msg   db "MiniOS v1.0 - Type 'help' for commands", 13, 10, 0

hello_msg    db "Hello, World! Welcome to MiniOS!", 0

help_msg     db "Available commands:", 13, 10
             db "  hello  - Print greeting", 13, 10
             db "  time   - Show current time (HH:MM:SS)", 13, 10
             db "  date   - Show current date (DD/MM/YYYY)", 13, 10
             db "  clear  - Clear the screen", 13, 10
             db "  help   - Show this help menu", 13, 10
             db "  about  - About this OS", 13, 10
             db "  calc   - e.g. calc 12+34  (ops: + - * /)", 13, 10
             db "  Up/Down arrows - Command history", 13, 10, 0

about_msg    db "MiniOS v1.0", 13, 10
             db "16-bit real-mode OS", 13, 10
             db "Built with NASM, runs on QEMU", 13, 10
             db "Supports: CLI, time/date, calculator,", 13, 10
             db "          command history (Up/Down)", 13, 10, 0

time_prefix  db "Time: ", 0
date_prefix  db "Date: ", 0
unknown_msg  db "Unknown command. Type 'help'.", 0
calc_err_msg db "Usage: calc 12+34  (ops: + - * /)", 0
div_zero_msg db "Error: Division by zero", 0

; ============================================================
; VARIABLES
; ============================================================
input_buf    times BUFFER_SIZE db 0
buf_index    db 0

calc_a       dw 0
calc_b       dw 0
calc_op      db 0

history_buf  times (HISTORY_SIZE * HISTORY_LEN) db 0
history_head db 0
history_count db 0
history_pos  db 0