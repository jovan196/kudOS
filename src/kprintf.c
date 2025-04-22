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
    } 
    else if (cursor_row > 0) {
        // Move to end of previous line, finding the last non-space character
        cursor_row--;
        
        // Find the last non-space character on the previous line
        cursor_col = VGA_WIDTH - 1;
        int index = cursor_row * VGA_WIDTH + cursor_col;
        
        // Walk back from the end to find first non-space character
        while (cursor_col > 0 && ((vga_buffer[index] & 0xFF) == ' ')) {
            cursor_col--;
            index--;
        }
        
        // If we found an actual character, move one position forward
        // (so we're at the position after the last character)
        if ((vga_buffer[index] & 0xFF) != ' ') {
            cursor_col++;
            if (cursor_col >= VGA_WIDTH) {
                cursor_col = 0;
                cursor_row++;
            }
        }
    }
    
    // Clear the character at current position
    int index = cursor_row * VGA_WIDTH + cursor_col;
    vga_buffer[index] = (default_color << 8) | ' ';
    
    // Update hardware cursor
    update_hardware_cursor();
}
