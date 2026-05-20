// kernel.c - Interactive VGA Text Mode OS with Calculator
// Writes directly to VGA memory at 0xB8000

#define VGA_MEMORY 0xB8000
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

// VGA Color codes
#define COLOR_BLACK 0
#define COLOR_BLUE 1
#define COLOR_GREEN 2
#define COLOR_CYAN 3
#define COLOR_RED 4
#define COLOR_MAGENTA 5
#define COLOR_BROWN 6
#define COLOR_LIGHT_GRAY 7
#define COLOR_DARK_GRAY 8
#define COLOR_LIGHT_BLUE 9
#define COLOR_LIGHT_GREEN 10
#define COLOR_LIGHT_CYAN 11
#define COLOR_LIGHT_RED 12
#define COLOR_LIGHT_MAGENTA 13
#define COLOR_YELLOW 14
#define COLOR_WHITE 15

// I/O ports for keyboard
#define KEYBOARD_DATA_PORT 0x60
#define KEYBOARD_STATUS_PORT 0x64

// Global variables
unsigned short* vga_buffer = (unsigned short*)VGA_MEMORY;
int cursor_x = 0;
int cursor_y = 0;
unsigned char current_color = 0x07;

// Calculator state
char calc_display[20] = "0";
int calc_num1 = 0;
int calc_num2 = 0;
char calc_op = 0;
int calc_result = 0;
int calc_entering_num2 = 0;

// Command buffer
char command_buffer[80];
int command_pos = 0;

// Command history
char command_history[8][80];
int history_count = 0;
int history_index = 0;

// Port I/O functions
static inline unsigned char inb(unsigned short port) {
    unsigned char result;
    __asm__ volatile("inb %1, %0" : "=a"(result) : "Nd"(port));
    return result;
}

static inline void outb(unsigned short port, unsigned char data) {
    __asm__ volatile("outb %0, %1" : : "a"(data), "Nd"(port));
}

// CMOS/RTC functions (Real-Time Clock)
unsigned char read_rtc(unsigned char reg) {
    outb(0x70, reg);  // Select register
    return inb(0x71); // Read value
}

// Convert BCD to binary
unsigned char bcd_to_binary(unsigned char bcd) {
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

// Get current time with timezone adjustment
void get_time(int* hour, int* minute, int* second) {
    *second = bcd_to_binary(read_rtc(0x00));
    *minute = bcd_to_binary(read_rtc(0x02));
    *hour = bcd_to_binary(read_rtc(0x04));
    
    // Add IST offset (UTC+5:30)
    *minute += 30;
    if (*minute >= 60) {
        *minute -= 60;
        *hour += 1;
    }
    
    *hour += 5;
    if (*hour >= 24) {
        *hour -= 24;
    }
}

// Get current date
void get_date(int* day, int* month, int* year) {
    *day = bcd_to_binary(read_rtc(0x07));
    *month = bcd_to_binary(read_rtc(0x08));
    *year = bcd_to_binary(read_rtc(0x09)) + 2000; // Assume 21st century
}

// Helper functions
unsigned short vga_entry(char c, unsigned char color) {
    return (unsigned short)c | (unsigned short)color << 8;
}

unsigned char make_color(unsigned char fg, unsigned char bg) {
    return fg | bg << 4;
}

void set_char(int x, int y, char c, unsigned char color) {
    if (x >= 0 && x < VGA_WIDTH && y >= 0 && y < VGA_HEIGHT) {
        int index = y * VGA_WIDTH + x;
        vga_buffer[index] = vga_entry(c, color);
    }
}

void clear_screen(unsigned char color) {
    for (int y = 0; y < VGA_HEIGHT; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            set_char(x, y, ' ', color);
        }
    }
    cursor_x = 0;
    cursor_y = 0;
}

void print_at(int x, int y, const char* str, unsigned char color) {
    int i = 0;
    while (str[i] != '\0') {
        if (x + i < VGA_WIDTH) {
            set_char(x + i, y, str[i], color);
        }
        i++;
    }
}

int strlen(const char* str) {
    int len = 0;
    while (str[len] != '\0') len++;
    return len;
}

void strcpy(char* dest, const char* src) {
    int i = 0;
    while (src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
}

int strcmp(const char* s1, const char* s2) {
    int i = 0;
    while (s1[i] != '\0' && s2[i] != '\0') {
        if (s1[i] != s2[i]) return s1[i] - s2[i];
        i++;
    }
    return s1[i] - s2[i];
}

void int_to_str(int num, char* str) {
    if (num == 0) {
        str[0] = '0';
        str[1] = '\0';
        return;
    }
    
    int is_negative = 0;
    if (num < 0) {
        is_negative = 1;
        num = -num;
    }
    
    int i = 0;
    while (num > 0) {
        str[i++] = '0' + (num % 10);
        num /= 10;
    }
    
    if (is_negative) str[i++] = '-';
    str[i] = '\0';
    
    // Reverse string
    for (int j = 0; j < i / 2; j++) {
        char temp = str[j];
        str[j] = str[i - j - 1];
        str[i - j - 1] = temp;
    }
}

void draw_hline(int x, int y, int length, char c, unsigned char color) {
    for (int i = 0; i < length; i++) {
        set_char(x + i, y, c, color);
    }
}

void draw_vline(int x, int y, int height, char c, unsigned char color) {
    for (int i = 0; i < height; i++) {
        set_char(x, y + i, c, color);
    }
}

void draw_box(int x, int y, int width, int height, unsigned char color) {
    set_char(x, y, '+', color);
    set_char(x + width - 1, y, '+', color);
    set_char(x, y + height - 1, '+', color);
    set_char(x + width - 1, y + height - 1, '+', color);
    
    draw_hline(x + 1, y, width - 2, '-', color);
    draw_hline(x + 1, y + height - 1, width - 2, '-', color);
    draw_vline(x, y + 1, height - 2, '|', color);
    draw_vline(x + width - 1, y + 1, height - 2, '|', color);
}

void fill_rect(int x, int y, int width, int height, char c, unsigned char color) {
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < width; col++) {
            set_char(x + col, y + row, c, color);
        }
    }
}

void draw_header() {
    unsigned char header_color = make_color(COLOR_WHITE, COLOR_BLUE);
    fill_rect(0, 0, VGA_WIDTH, 1, ' ', header_color);
    print_at(2, 0, "My OS v1.0 - Interactive Mode", header_color);
    
    // Show live time in header
    int hour, minute, second;
    get_time(&hour, &minute, &second);
    
    char time_str[10];
    time_str[0] = (hour / 10) + '0';
    time_str[1] = (hour % 10) + '0';
    time_str[2] = ':';
    time_str[3] = (minute / 10) + '0';
    time_str[4] = (minute % 10) + '0';
    time_str[5] = ':';
    time_str[6] = (second / 10) + '0';
    time_str[7] = (second % 10) + '0';
    time_str[8] = '\0';
    
    print_at(VGA_WIDTH - 10, 0, time_str, header_color);
}

void draw_status_bar() {
    unsigned char status_color = make_color(COLOR_BLACK, COLOR_LIGHT_GRAY);
    fill_rect(0, VGA_HEIGHT - 1, VGA_WIDTH, 1, ' ', status_color);
    print_at(2, VGA_HEIGHT - 1, "Commands: help, clear, calc, time, date, about", status_color);
}

void draw_calculator() {
    unsigned char box_color = make_color(COLOR_YELLOW, COLOR_BLACK);
    unsigned char btn_color = make_color(COLOR_BLACK, COLOR_LIGHT_GRAY);
    unsigned char display_color = make_color(COLOR_WHITE, COLOR_BLUE);
    
    // Calculator box
    draw_box(50, 2, 28, 20, box_color);
    print_at(52, 2, "[ CALCULATOR ]", box_color);
    
    // Display
    fill_rect(52, 4, 24, 1, ' ', display_color);
    print_at(53, 4, calc_display, display_color);
    
    // Buttons - show actual keys to press
    print_at(52, 6,  "Press: 7  8  9  /", btn_color);
    print_at(52, 8,  "       4  5  6  *", btn_color);
    print_at(52, 10, "       1  2  3  -", btn_color);
    print_at(52, 12, "       0  =  +", btn_color);
    
    // Instructions
    print_at(52, 15, "CALCULATOR MODE:", make_color(COLOR_YELLOW, COLOR_BLACK));
    print_at(52, 16, "1.Clear prompt(Enter)", make_color(COLOR_WHITE, COLOR_BLACK));
    print_at(52, 17, "2.Type: 7+3", make_color(COLOR_WHITE, COLOR_BLACK));
    print_at(52, 18, "3.Press = or Enter", make_color(COLOR_WHITE, COLOR_BLACK));
    print_at(52, 19, "4.See result!", make_color(COLOR_LIGHT_GREEN, COLOR_BLACK));
}

void update_calc_display() {
    unsigned char display_color = make_color(COLOR_WHITE, COLOR_BLUE);
    unsigned char op_color = make_color(COLOR_YELLOW, COLOR_BLACK);
    
    fill_rect(52, 4, 24, 1, ' ', display_color);
    print_at(53, 4, calc_display, display_color);
    
    // Show active operator
    if (calc_op != 0 && calc_entering_num2 == 1) {
        char op_str[10] = "Op: ";
        op_str[4] = calc_op;
        op_str[5] = '\0';
        print_at(70, 4, op_str, op_color);
    }
}

void highlight_calc_button(char key) {
    // Just flash the display to show input was received
    unsigned char flash_color = make_color(COLOR_YELLOW, COLOR_RED);
    unsigned char normal_color = make_color(COLOR_WHITE, COLOR_BLUE);
    
    // Flash the display
    fill_rect(52, 4, 24, 1, ' ', flash_color);
    print_at(53, 4, calc_display, flash_color);
    
    // Small delay
    for (volatile int i = 0; i < 500000; i++);
    
    // Restore
    fill_rect(52, 4, 24, 1, ' ', normal_color);
    print_at(53, 4, calc_display, normal_color);
}

void calc_button_press(char key) {
    // Visual feedback
    highlight_calc_button(key);
    
    if (key >= '0' && key <= '9') {
        // Number input
        if (calc_entering_num2 == 0) {
            // Entering first number
            if (strcmp(calc_display, "0") == 0 || strcmp(calc_display, "Error") == 0) {
                calc_display[0] = key;
                calc_display[1] = '\0';
            } else if (strlen(calc_display) < 15) {
                int len = strlen(calc_display);
                calc_display[len] = key;
                calc_display[len + 1] = '\0';
            }
        } else {
            // Entering second number
            if (strcmp(calc_display, "0") == 0) {
                calc_display[0] = key;
                calc_display[1] = '\0';
            } else if (strlen(calc_display) < 15) {
                int len = strlen(calc_display);
                calc_display[len] = key;
                calc_display[len + 1] = '\0';
            }
        }
    } else if (key == '+' || key == '-' || key == '*' || key == '/') {
        // Operator - store first number
        calc_num1 = 0;
        int i = 0;
        int is_negative = 0;
        
        if (calc_display[0] == '-') {
            is_negative = 1;
            i = 1;
        }
        
        while (calc_display[i] != '\0') {
            calc_num1 = calc_num1 * 10 + (calc_display[i] - '0');
            i++;
        }
        
        if (is_negative) calc_num1 = -calc_num1;
        
        calc_op = key;
        calc_entering_num2 = 1;
        strcpy(calc_display, "0");
    } else if (key == '=' || key == '\n') {
        // Calculate result
        if (calc_op != 0 && calc_entering_num2 == 1) {
            calc_num2 = 0;
            int i = 0;
            int is_negative = 0;
            
            if (calc_display[0] == '-') {
                is_negative = 1;
                i = 1;
            }
            
            while (calc_display[i] != '\0') {
                calc_num2 = calc_num2 * 10 + (calc_display[i] - '0');
                i++;
            }
            
            if (is_negative) calc_num2 = -calc_num2;
            
            if (calc_op == '+') calc_result = calc_num1 + calc_num2;
            else if (calc_op == '-') calc_result = calc_num1 - calc_num2;
            else if (calc_op == '*') calc_result = calc_num1 * calc_num2;
            else if (calc_op == '/') {
                if (calc_num2 == 0) {
                    strcpy(calc_display, "Error");
                    update_calc_display();
                    calc_op = 0;
                    calc_entering_num2 = 0;
                    return;
                }
                calc_result = calc_num1 / calc_num2;
            }
            
            int_to_str(calc_result, calc_display);
            calc_op = 0;
            calc_entering_num2 = 0;
        }
    } else if (key == 'c' || key == 'C') {
        // Clear
        strcpy(calc_display, "0");
        calc_num1 = 0;
        calc_num2 = 0;
        calc_op = 0;
        calc_result = 0;
        calc_entering_num2 = 0;
    }
    
    update_calc_display();
}

void draw_command_area() {
    unsigned char border_color = make_color(COLOR_CYAN, COLOR_BLACK);
    draw_box(1, 2, 47, 20, border_color);
    print_at(3, 2, "[ TERMINAL ]", border_color);
}

void print_prompt() {
    unsigned char prompt_color = make_color(COLOR_LIGHT_GREEN, COLOR_BLACK);
    print_at(3, cursor_y, ">", prompt_color);
    cursor_x = 5;
}

void process_command() {
    command_buffer[command_pos] = '\0';
    
    // Save to history if not empty
    if (command_pos > 0) {
        // Shift history
        for (int i = 7; i > 0; i--) {
            strcpy(command_history[i], command_history[i-1]);
        }
        strcpy(command_history[0], command_buffer);
        if (history_count < 8) history_count++;
        history_index = -1; // Reset history navigation
    }
    
    unsigned char text_color = make_color(COLOR_LIGHT_GRAY, COLOR_BLACK);
    unsigned char result_color = make_color(COLOR_YELLOW, COLOR_BLACK);
    
    cursor_y++;
    
    // Check if we need to scroll
    if (cursor_y > 19) {
        // Scroll terminal area up
        for (int y = 4; y < 19; y++) {
            for (int x = 2; x < 47; x++) {
                int src_index = (y + 1) * VGA_WIDTH + x;
                int dst_index = y * VGA_WIDTH + x;
                vga_buffer[dst_index] = vga_buffer[src_index];
            }
        }
        // Clear last line
        for (int x = 2; x < 47; x++) {
            set_char(x, 19, ' ', text_color);
        }
        cursor_y = 19;
    }
    
    if (strcmp(command_buffer, "help") == 0) {
        print_at(3, cursor_y++, "Available commands:", text_color);
        print_at(3, cursor_y++, "  help    - Show this help", text_color);
        print_at(3, cursor_y++, "  clear   - Clear screen", text_color);
        print_at(3, cursor_y++, "  calc    - Calculator info", text_color);
        print_at(3, cursor_y++, "  clrcalc - Clear calculator", text_color);
        print_at(3, cursor_y++, "  time    - Show current time", text_color);
        print_at(3, cursor_y++, "  date    - Show current date", text_color);
        print_at(3, cursor_y++, "  about   - About this OS", text_color);
    } else if (strcmp(command_buffer, "clear") == 0) {
        // Clear command area
        fill_rect(2, 3, 45, 18, ' ', make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
        cursor_y = 4;
        print_at(3, cursor_y++, "Screen cleared!", result_color);
    } else if (strcmp(command_buffer, "clrcalc") == 0) {
        // Clear calculator
        strcpy(calc_display, "0");
        calc_num1 = 0;
        calc_num2 = 0;
        calc_op = 0;
        calc_result = 0;
        calc_entering_num2 = 0;
        update_calc_display();
        print_at(3, cursor_y++, "Calculator cleared!", result_color);
    } else if (strcmp(command_buffer, "calc") == 0) {
        print_at(3, cursor_y++, "Calculator Usage:", text_color);
        print_at(3, cursor_y++, "1. Type numbers when prompt", text_color);
        print_at(3, cursor_y++, "   is empty (no text)", text_color);
        print_at(3, cursor_y++, "2. Use +,-,*,/ operators", text_color);
        print_at(3, cursor_y++, "3. Press = to calculate", text_color);
        print_at(3, cursor_y++, "4. Type 'clrcalc' to clear", text_color);
    } else if (strcmp(command_buffer, "about") == 0) {
        print_at(3, cursor_y++, "My OS v1.0", result_color);
        print_at(3, cursor_y++, "Interactive text-mode OS", text_color);
        print_at(3, cursor_y++, "Written in C", text_color);
        print_at(3, cursor_y++, "VGA memory: 0xB8000", text_color);
    } else if (strcmp(command_buffer, "time") == 0) {
        int hour, minute, second;
        get_time(&hour, &minute, &second);
        
        char time_str[20];
        char temp[5];
        
        // Build time string HH:MM:SS
        time_str[0] = '\0';
        
        // Hour
        if (hour < 10) {
            time_str[0] = '0';
            time_str[1] = '0' + hour;
            time_str[2] = '\0';
        } else {
            int_to_str(hour, temp);
            strcpy(time_str, temp);
        }
        
        // Add colon
        int len = strlen(time_str);
        time_str[len] = ':';
        time_str[len + 1] = '\0';
        
        // Minute
        if (minute < 10) {
            len = strlen(time_str);
            time_str[len] = '0';
            time_str[len + 1] = '0' + minute;
            time_str[len + 2] = '\0';
        } else {
            int_to_str(minute, temp);
            len = strlen(time_str);
            strcpy(time_str + len, temp);
        }
        
        // Add colon
        len = strlen(time_str);
        time_str[len] = ':';
        time_str[len + 1] = '\0';
        
        // Second
        if (second < 10) {
            len = strlen(time_str);
            time_str[len] = '0';
            time_str[len + 1] = '0' + second;
            time_str[len + 2] = '\0';
        } else {
            int_to_str(second, temp);
            len = strlen(time_str);
            strcpy(time_str + len, temp);
        }
        
        print_at(3, cursor_y++, "Current time:", text_color);
        print_at(3, cursor_y++, time_str, result_color);
    } else if (strcmp(command_buffer, "date") == 0) {
        int day, month, year;
        get_date(&day, &month, &year);
        
        char date_str[30];
        char temp[10];
        
        // Build date string DD/MM/YYYY
        date_str[0] = '\0';
        
        // Day
        if (day < 10) {
            date_str[0] = '0';
            date_str[1] = '0' + day;
            date_str[2] = '\0';
        } else {
            int_to_str(day, temp);
            strcpy(date_str, temp);
        }
        
        // Add slash
        int len = strlen(date_str);
        date_str[len] = '/';
        date_str[len + 1] = '\0';
        
        // Month
        if (month < 10) {
            len = strlen(date_str);
            date_str[len] = '0';
            date_str[len + 1] = '0' + month;
            date_str[len + 2] = '\0';
        } else {
            int_to_str(month, temp);
            len = strlen(date_str);
            strcpy(date_str + len, temp);
        }
        
        // Add slash
        len = strlen(date_str);
        date_str[len] = '/';
        date_str[len + 1] = '\0';
        
        // Year
        int_to_str(year, temp);
        len = strlen(date_str);
        strcpy(date_str + len, temp);
        
        print_at(3, cursor_y++, "Current date:", text_color);
        print_at(3, cursor_y++, date_str, result_color);
    } else if (command_pos > 0) {
        print_at(3, cursor_y++, "Unknown command", make_color(COLOR_LIGHT_RED, COLOR_BLACK));
    }
    
    cursor_y++;
    
    // Check if we need to scroll after printing output
    if (cursor_y > 19) {
        // Scroll terminal area up
        for (int y = 4; y < 19; y++) {
            for (int x = 2; x < 47; x++) {
                int src_index = (y + 1) * VGA_WIDTH + x;
                int dst_index = y * VGA_WIDTH + x;
                vga_buffer[dst_index] = vga_buffer[src_index];
            }
        }
        // Clear last line
        for (int x = 2; x < 47; x++) {
            set_char(x, 19, ' ', text_color);
        }
        cursor_y = 19;
    }
    
    command_pos = 0;
    print_prompt();
}

// Global shift state
int shift_pressed = 0;

// Debug display position
int debug_x = 3;
int debug_y = 21;

void show_scancode_debug(unsigned char scancode) {
    unsigned char debug_color = make_color(COLOR_YELLOW, COLOR_BLACK);
    char hex_chars[] = "0123456789ABCDEF";
    
    print_at(debug_x, debug_y, "Last key: 0x", debug_color);
    set_char(debug_x + 12, debug_y, hex_chars[scancode >> 4], debug_color);
    set_char(debug_x + 13, debug_y, hex_chars[scancode & 0x0F], debug_color);
}

void handle_keyboard_input(unsigned char scancode) {
    // Show debug info
    show_scancode_debug(scancode);
    
    // Track shift key state
    if (scancode == 0x2A || scancode == 0x36) {
        shift_pressed = 1;
        return;
    }
    if (scancode == 0xAA || scancode == 0xB6) {
        shift_pressed = 0;
        return;
    }
    
    // Extended scancode to ASCII mapping
    char c = 0;
    
    // Check for Shift combinations ONLY when shift is actually pressed
    if (shift_pressed) {
        if (scancode == 0x09) {
            c = '*';      // Shift+8 = *
            shift_pressed = 0; // Reset shift after use
        }
        else if (scancode == 0x0D) {
            c = '+'; // Shift+= = +
            shift_pressed = 0; // Reset shift after use
        }
    }
    
    // Direct scancode mapping for special keys (only if c is still 0)
    if (c == 0) {
        if (scancode == 0x35) c = '/';        // Forward slash
        else if (scancode == 0x0C) c = '-';   // Minus
        else if (scancode == 0x0D) c = '=';   // Equals
        else if (scancode == 0x1C) c = '\n';  // Enter
        else if (scancode == 0x0E) c = '\b';  // Backspace
        else if (scancode == 0x39) c = ' ';   // Space
        else if (scancode == 0x37) c = '*';   // Numpad *
        else if (scancode == 0x4A) c = '-';   // Numpad -
        else if (scancode == 0x4E) c = '+';   // Numpad +
        else if (scancode == 0xB5) c = '/';   // Numpad /
        else if (scancode == 0x1E) c = 'a';
        else if (scancode == 0x30) c = 'b';
        else if (scancode == 0x2E) c = 'c';
        else if (scancode == 0x20) c = 'd';
        else if (scancode == 0x12) c = 'e';
        else if (scancode == 0x21) c = 'f';
        else if (scancode == 0x22) c = 'g';
        else if (scancode == 0x23) c = 'h';
        else if (scancode == 0x17) c = 'i';
        else if (scancode == 0x24) c = 'j';
        else if (scancode == 0x25) c = 'k';
        else if (scancode == 0x26) c = 'l';
        else if (scancode == 0x32) c = 'm';
        else if (scancode == 0x31) c = 'n';
        else if (scancode == 0x18) c = 'o';
        else if (scancode == 0x19) c = 'p';
        else if (scancode == 0x10) c = 'q';
        else if (scancode == 0x13) c = 'r';
        else if (scancode == 0x1F) c = 's';
        else if (scancode == 0x14) c = 't';
        else if (scancode == 0x16) c = 'u';
        else if (scancode == 0x2F) c = 'v';
        else if (scancode == 0x11) c = 'w';
        else if (scancode == 0x2D) c = 'x';
        else if (scancode == 0x15) c = 'y';
        else if (scancode == 0x2C) c = 'z';
        else if (scancode == 0x02) c = '1';
        else if (scancode == 0x03) c = '2';
        else if (scancode == 0x04) c = '3';
        else if (scancode == 0x05) c = '4';
        else if (scancode == 0x06) c = '5';
        else if (scancode == 0x07) c = '6';
        else if (scancode == 0x08) c = '7';
        else if (scancode == 0x09) c = '8';  // Regular 8, not Shift+8
        else if (scancode == 0x0A) c = '9';
        else if (scancode == 0x0B) c = '0';
    }
    
    if (c == 0) {
        // Check for arrow keys (they send extended scancodes)
        // Up arrow = 0x48, Down arrow = 0x50
        if (scancode == 0x48) {
            // Up arrow - previous command
            if (history_count > 0 && history_index < history_count - 1) {
                history_index++;
                // Clear current command
                for (int i = 0; i < command_pos; i++) {
                    set_char(cursor_x + i, cursor_y, ' ', make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
                }
                // Load history
                strcpy(command_buffer, command_history[history_index]);
                command_pos = strlen(command_buffer);
                // Display
                for (int i = 0; i < command_pos; i++) {
                    set_char(cursor_x + i, cursor_y, command_buffer[i], make_color(COLOR_WHITE, COLOR_BLACK));
                }
            }
            return;
        } else if (scancode == 0x50) {
            // Down arrow - next command
            if (history_index > 0) {
                history_index--;
                // Clear current command
                for (int i = 0; i < command_pos; i++) {
                    set_char(cursor_x + i, cursor_y, ' ', make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
                }
                // Load history
                strcpy(command_buffer, command_history[history_index]);
                command_pos = strlen(command_buffer);
                // Display
                for (int i = 0; i < command_pos; i++) {
                    set_char(cursor_x + i, cursor_y, command_buffer[i], make_color(COLOR_WHITE, COLOR_BLACK));
                }
            } else if (history_index == 0) {
                history_index = -1;
                // Clear command
                for (int i = 0; i < command_pos; i++) {
                    set_char(cursor_x + i, cursor_y, ' ', make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
                }
                command_pos = 0;
                command_buffer[0] = '\0';
            }
            return;
        }
        
        return; // Unknown key
    }
    
    // Handle Enter
    if (c == '\n') {
        if (command_pos > 0) {
            process_command();
        } else {
            calc_button_press('=');
        }
        return;
    }
    
    // Handle Backspace
    if (c == '\b') {
        if (command_pos > 0) {
            command_pos--;
            set_char(cursor_x + command_pos, cursor_y, ' ', make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
        }
        return;
    }
    
    // Handle letters - always go to command buffer
    if (c >= 'a' && c <= 'z') {
        if (command_pos < 70) {
            command_buffer[command_pos] = c;
            set_char(cursor_x + command_pos, cursor_y, c, make_color(COLOR_WHITE, COLOR_BLACK));
            command_pos++;
        }
        return;
    }
    
    // Handle space - goes to command buffer
    if (c == ' ') {
        if (command_pos < 70) {
            command_buffer[command_pos] = c;
            set_char(cursor_x + command_pos, cursor_y, c, make_color(COLOR_WHITE, COLOR_BLACK));
            command_pos++;
        }
        return;
    }
    
    // Numbers - go to calculator only if no command is being typed
    if (c >= '0' && c <= '9') {
        if (command_pos == 0) {
            calc_button_press(c);
        }
        return;
    }
    
    // Operators - go to calculator only if no command is being typed
    if (c == '+' || c == '-' || c == '*' || c == '/' || c == '=') {
        if (command_pos == 0) {
            calc_button_press(c);
        }
        return;
    }
}

void kernel_main(void) {
    clear_screen(make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
    
    draw_header();
    draw_status_bar();
    draw_command_area();
    draw_calculator();
    
    cursor_y = 4;
    cursor_x = 3;
    
    print_at(3, cursor_y++, "Welcome to My OS!", make_color(COLOR_YELLOW, COLOR_BLACK));
    print_at(3, cursor_y++, "Type 'help' for commands", make_color(COLOR_LIGHT_GRAY, COLOR_BLACK));
    cursor_y++;
    
    print_prompt();
    
    // Main loop - read keyboard input and update clock
    int last_second = -1;
    
    while (1) {
        // Update clock in header every second
        int hour, minute, second;
        get_time(&hour, &minute, &second);
        
        if (second != last_second) {
            last_second = second;
            
            // Update time display in header
            unsigned char header_color = make_color(COLOR_WHITE, COLOR_BLUE);
            char time_str[10];
            time_str[0] = (hour / 10) + '0';
            time_str[1] = (hour % 10) + '0';
            time_str[2] = ':';
            time_str[3] = (minute / 10) + '0';
            time_str[4] = (minute % 10) + '0';
            time_str[5] = ':';
            time_str[6] = (second / 10) + '0';
            time_str[7] = (second % 10) + '0';
            time_str[8] = '\0';
            
            print_at(VGA_WIDTH - 10, 0, time_str, header_color);
        }
        
        // Handle keyboard input
        unsigned char status = inb(KEYBOARD_STATUS_PORT);
        if (status & 0x01) {
            unsigned char scancode = inb(KEYBOARD_DATA_PORT);
            if (scancode < 0x80) {  // Key press (not release)
                handle_keyboard_input(scancode);
            }
        }
    }
}
