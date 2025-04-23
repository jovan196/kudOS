#include <stdarg.h>
#include <stdint.h>
#include "header/port.h"
#include "header/kprintf.h"

#define VGA_ADDRESS 0xB8000
#define VGA_WIDTH 80
#define VGA_HEIGHT 25

// VGA cursor control ports
#define VGA_CTRL_REGISTER 0x3D4
#define VGA_DATA_REGISTER 0x3D5
#define VGA_CURSOR_HIGH 0xE
#define VGA_CURSOR_LOW 0xF

static uint16_t *vga_buffer = (uint16_t*) VGA_ADDRESS;
static int cursor_row = 0, cursor_col = 0;
static uint8_t default_color = 0x07; // light grey on black

// Function to update hardware cursor position
static void update_hardware_cursor(void) {
    // Calculate cursor position
    uint16_t position = cursor_row * VGA_WIDTH + cursor_col;
    
    // Update the hardware cursor
    outb(VGA_CTRL_REGISTER, VGA_CURSOR_HIGH);  // Set high cursor byte
    outb(VGA_DATA_REGISTER, (position >> 8) & 0xFF);
    outb(VGA_CTRL_REGISTER, VGA_CURSOR_LOW);   // Set low cursor byte
    outb(VGA_DATA_REGISTER, position & 0xFF);
}

// Make kputchar exported (remove static)
void kputchar(char c) {
    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else {
        int index = cursor_row * VGA_WIDTH + cursor_col;
        vga_buffer[index] = (default_color << 8) | c;
        cursor_col++;
        if (cursor_col >= VGA_WIDTH) {
            cursor_col = 0;
            cursor_row++;
        }
    }
    if (cursor_row >= VGA_HEIGHT) {
         cursor_row = 0; // simple wrap-around
    }
    
    // Update hardware cursor after changing position
    update_hardware_cursor();
}

void printf(const char *format, ...) {
   va_list args;
   va_start(args, format);
   for (const char *p = format; *p; p++){
       if (*p == '%') {
           p++;
           if (*p == 's') {
              char *str = va_arg(args, char*);
              while(*str)
                  kputchar(*str++);
           } else if (*p == 'd') {
             int num = va_arg(args, int);
             char buf[16];
             int i = 0;
             if (num == 0) { kputchar('0'); continue; }
             if (num < 0) { kputchar('-'); num = -num; }
             while(num > 0 && i < 15) {
                buf[i++] = '0' + (num % 10);
                num /= 10;
             }
             for (int j = i - 1; j >= 0; j--)
                kputchar(buf[j]);
           } else if (*p == 'x') {
             int num = va_arg(args, int);
             char hex[9];
             hex[8] = '\0';
             for (int i = 7; i >= 0; i--) {
                int v = num & 0xF;
                hex[i] = (v < 10) ? ('0' + v) : ('a' + v - 10);
                num >>= 4;
             }
             for (int i = 0; hex[i] != '\0'; i++)
                 kputchar(hex[i]);
           } else {
              kputchar('%');
              kputchar(*p);
           }
       } else {
         kputchar(*p);
       }
   }
   va_end(args);
}

void clear_display(void) {
    // Fill entire screen with spaces
    for (int i = 0; i < VGA_HEIGHT * VGA_WIDTH; i++) {
        vga_buffer[i] = (default_color << 8) | ' ';
    }
    
    // Reset cursor position
    cursor_row = 0;
    cursor_col = 0;
    
    // Update hardware cursor
    update_hardware_cursor();
}

void handle_backspace(void) {
    if (cursor_col > 0) {
        // Move back one position
        cursor_col--;
        
        // Clear the character at current position
        int index = cursor_row * VGA_WIDTH + cursor_col;
        vga_buffer[index] = (default_color << 8) | ' ';
    } 
    else if (cursor_row > 0) {
        // Move up one line
        cursor_row--;
        // Find last non-space character on that line
        int col, idx;
        for (col = VGA_WIDTH - 1; col >= 0; col--) {
            idx = cursor_row * VGA_WIDTH + col;
            if ((vga_buffer[idx] & 0xFF) != ' ')
                break;
        }
        // Position cursor just after that character (or at 0 if none)
        cursor_col = (col < 0) ? 0 : (col + 1);
        // Delete the character before the cursor
        if (cursor_col > 0) {
            cursor_col--;
            idx = cursor_row * VGA_WIDTH + cursor_col;
            vga_buffer[idx] = (default_color << 8) | ' ';
        }
    }
    
    // Update hardware cursor
    update_hardware_cursor();
}
