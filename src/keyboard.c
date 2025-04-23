#include "header/keyboard.h"
#include "header/portio.h"
#include "header/framebuffer.h"
#include "header/interrupt.h"
#include "header/kprintf.h"

#define KEYBOARD_DATA_PORT 0x60

// Modifier key scancodes
#define SCANCODE_LSHIFT 0x2A
#define SCANCODE_RSHIFT 0x36
#define SCANCODE_LSHIFT_RELEASE 0xAA
#define SCANCODE_RSHIFT_RELEASE 0xB6
#define SCANCODE_CAPS_LOCK 0x3A

// State tracking for modifier keys
static int shift_pressed = 0;
static int caps_lock_on = 0;

// Regular keymap (no shift)
static const char keyboard_scancode_1_to_ascii_map[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b', 
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',         
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',             
    0,  '\\','z','x','c','v','b','n','m',',','.','/',                 
    0,  '*', 0,  ' ', 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0
};

// Shift keymap
static const char keyboard_shift_map[128] = {
    0,  27, '!','@','#','$','%','^','&','*','(',')','_','+', '\b', 
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',         
    0,  'A','S','D','F','G','H','J','K','L',':','"','~',             
    0,  '|','Z','X','C','V','B','N','M','<','>','?',                 
    0,  '*', 0,  ' ', 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
    0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0
};

// External reference to the logo display state
extern int logo_display_active;

char keyboard_read_char(void) {
    uint8_t scancode = in(KEYBOARD_DATA_PORT);
    
    // Handle modifier keys
    if (scancode == SCANCODE_LSHIFT || scancode == SCANCODE_RSHIFT) {
        shift_pressed = 1;
        return 0;
    } else if (scancode == SCANCODE_LSHIFT_RELEASE || scancode == SCANCODE_RSHIFT_RELEASE) {
        shift_pressed = 0;
        return 0;
    } else if (scancode == SCANCODE_CAPS_LOCK) {
        caps_lock_on = !caps_lock_on;
        return 0;
    }
    
    // Only handle key presses (not releases)
    if (scancode < 0x80) {
        char c;
        
        // Apply shift for regular letters if either shift is pressed or caps lock is on (but not both)
        if ((scancode >= 0x10 && scancode <= 0x19) ||  // Q-P
            (scancode >= 0x1E && scancode <= 0x26) ||  // A-L
            (scancode >= 0x2C && scancode <= 0x32)) {  // Z-M
            
            // For letters, shift XOR caps_lock determines case
            if (shift_pressed != caps_lock_on) {
                c = keyboard_shift_map[scancode];
            } else {
                c = keyboard_scancode_1_to_ascii_map[scancode];
            }
        } else {
            // For non-letters, only shift matters
            if (shift_pressed) {
                c = keyboard_shift_map[scancode];
            } else {
                c = keyboard_scancode_1_to_ascii_map[scancode];
            }
        }
        
        return c;
    }
    
    return 0;
}

void keyboard_isr(void) {
    char c = keyboard_read_char();
    
    // Check if we're in logo display mode
    if (logo_display_active) {
        if (c != 0) {  // Any valid keypress
            logo_display_active = 0;
            clear_display();
            printf("Ketikkan sesuatu (SHIFT dan CAPS LOCK disupport): ");
        }
    } else {
        // Normal keyboard handling (when not in logo mode)
        if (c != 0) {
            if (c == '\b') {
                handle_backspace();
            } else {
                kputchar(c);
            }
        }
    }
    
    pic_ack(IRQ_KEYBOARD);
}
