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

#define SCROLLBACK_LINES 1024

static uint16_t *vga_buffer = (uint16_t*) VGA_ADDRESS;
static int cursor_row = 0, cursor_col = 0;
static int saved_cursor_row = 0, saved_cursor_col = 0;
static uint8_t default_color = 0x07; // light grey on black

// Scrollback buffer storing recent lines (each entry holds 80 screen cells)
static uint16_t scroll_buffer[SCROLLBACK_LINES][VGA_WIDTH];
static int scroll_start = 0;    // oldest line index
static int scroll_count = 0;    // number of buffered lines
static int view_offset = 0;     // lines above bottom in view

// Ensure TRUE/FALSE are defined
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

// Attribute for blanking lines
#define BLANK_CHAR_ATTRIBUTE 0x07 // Example: White on Black

// Variables for scrolling state
static int is_scrolling = FALSE;
static int saved_cursor_row;
static int saved_cursor_col;

#define BLANK_ATTRIBUTE 0x07 // Standard white on black for blank areas

// Function to update hardware cursor position
static void update_hardware_cursor(void) {
    // Use saved cursor when view_offset active for static prompt cursor
    int row = (view_offset == 0) ? cursor_row : saved_cursor_row;
    int col = (view_offset == 0) ? cursor_col : saved_cursor_col;
    uint16_t position = row * VGA_WIDTH + col;
     
    // Update the hardware cursor
    outb(VGA_CTRL_REGISTER, VGA_CURSOR_HIGH);
    outb(VGA_DATA_REGISTER, (position >> 8) & 0xFF);
    outb(VGA_CTRL_REGISTER, VGA_CURSOR_LOW);
    outb(VGA_DATA_REGISTER, position & 0xFF);
}

// Refresh visible screen from scroll buffer or live screen if no scrollback
static void refresh_screen(void) {
    for (int r = 0; r < VGA_HEIGHT; r++) {
        int conceptual_idx = scroll_count - view_offset - VGA_HEIGHT + r;
        for (int c = 0; c < VGA_WIDTH; c++) {
            int pos = r * VGA_WIDTH + c;
            if (conceptual_idx < 0 || conceptual_idx >= scroll_count) {
                // blank cell
                vga_buffer[pos] = (BLANK_ATTRIBUTE << 8) | ' ';
            } else {
                int actual_buffer_idx = (scroll_start + conceptual_idx) % SCROLLBACK_LINES;
                // copy saved cell (char+attr)
                vga_buffer[pos] = scroll_buffer[actual_buffer_idx][c];
            }
        }
    }
    update_hardware_cursor();
}

void scroll_up(void) {
    // Save cursor position on first scroll action if not already scrolling
    // and if there's something to scroll (scroll_count > 0)
    if (!is_scrolling && scroll_count > 0) {
        saved_cursor_row = cursor_row;
        saved_cursor_col = cursor_col;
        is_scrolling = TRUE;
    }

    // Condition from user summary: allows scrolling up if view_offset can be incremented
    // This allows view_offset to reach scroll_count - 2.
    // e.g. if scroll_count = 2, view_offset can become 1.
    // e.g. if scroll_count = 1, view_offset cannot increment from 0.
    if (view_offset < scroll_count - 1) {
        view_offset++;
        refresh_screen();
    }
    // else: optionally indicate top of buffer reached (e.g., beep)
}

void scroll_down(void) {
    if (!is_scrolling) { // Not in scroll mode, nothing to do
        return;
    }

    if (view_offset > 0) {
        view_offset--;
        refresh_screen();
        if (view_offset == 0) { // Reached live view
            is_scrolling = FALSE;
            // update_hardware_cursor() will now use live cursor_row/col
            // The cursor should be restored to where it was (end of current input line)
            // which is handled by update_hardware_cursor when is_scrolling is FALSE.
        }
    }
    // else: optionally indicate bottom of buffer reached (e.g., beep)
}

// Make kputchar exported (remove static)
void kputchar(char c) {
    if (view_offset != 0) {
        view_offset = 0; // reset view on new output
    }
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
        // capture top line
        int buf_idx;
        if (scroll_count < SCROLLBACK_LINES) {
            buf_idx = (scroll_start + scroll_count) % SCROLLBACK_LINES;
            scroll_count++;
        } else {
            buf_idx = scroll_start;
            scroll_start = (scroll_start + 1) % SCROLLBACK_LINES;
        }
        // copy disappearing line
        for (int c = 0; c < VGA_WIDTH; c++) {
            scroll_buffer[buf_idx][c] = vga_buffer[c];
        }
        // scroll screen up by one line
        for (int r = 1; r < VGA_HEIGHT; r++) {
            for (int c = 0; c < VGA_WIDTH; c++) {
                vga_buffer[(r-1)*VGA_WIDTH + c] = vga_buffer[r*VGA_WIDTH + c];
            }
        }
        // clear last line
        for (int c = 0; c < VGA_WIDTH; c++) {
            vga_buffer[(VGA_HEIGHT-1)*VGA_WIDTH + c] = (default_color<<8)|' ';
        }
        cursor_row = VGA_HEIGHT - 1;
    }
    // After writing, update hardware cursor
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
    scroll_start = 0;
    scroll_count = 0;
    view_offset = 0;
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
