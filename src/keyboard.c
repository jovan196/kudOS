#include "header/keyboard.h"
#include "header/portio.h"
#include "header/framebuffer.h"
#include "header/interrupt.h"
#include "header/kprintf.h"  // for scroll_up, scroll_down

extern int view_offset;
extern int is_scrolling;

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

// Last raw scancode read (for special keys)
static uint8_t last_scancode = 0;

// Arrow key scancodes
#define SCANCODE_ARROW_UP    0x48
#define SCANCODE_ARROW_DOWN  0x50
#define SCANCODE_PAGE_UP     0x49
#define SCANCODE_PAGE_DOWN   0x51
#define SCANCODE_ESC         0x01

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

// Extended scancode flag
static bool ext_flag = false;

// Extended scancode prefix state
static bool ext_scancode = false;

// External reference to the logo display state
extern int logo_display_active;

// Add global keyboard driver state
struct KeyboardDriverState keyboard_state = { .keyboard_input_on = false, .keyboard_buffer = 0 };

// Function to activate and deactivate keyboard input buffering
void keyboard_state_activate(void) {
    keyboard_state.keyboard_input_on = true;
}

void keyboard_state_deactivate(void) {
    keyboard_state.keyboard_input_on = false;
}

void get_keyboard_buffer(char *buf) {
    *buf = keyboard_state.keyboard_buffer;
}

char keyboard_read_char(void) {
    uint8_t scancode = in(KEYBOARD_DATA_PORT);
    // Handle extended prefix
    if (scancode == 0xE0) {
        ext_flag = true;
        return 0;
    }
    last_scancode = scancode;
    // If extended flag was set, treat this scancode as extended
    if (ext_flag) {
        scancode |= 0x80; // mark extended
        last_scancode = scancode;
        ext_flag = false;
        return 0;
    }
    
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
    // Read raw scancode first
    uint8_t sc = in(KEYBOARD_DATA_PORT);
    // Shift and caps lock handling
    if (sc == SCANCODE_LSHIFT || sc == SCANCODE_RSHIFT) {
        shift_pressed = 1;
        pic_ack(IRQ_KEYBOARD);
        return;
    }
    if (sc == SCANCODE_LSHIFT_RELEASE || sc == SCANCODE_RSHIFT_RELEASE) {
        shift_pressed = 0;
        pic_ack(IRQ_KEYBOARD);
        return;
    }
    if (sc == SCANCODE_CAPS_LOCK) {
        caps_lock_on = !caps_lock_on;
        pic_ack(IRQ_KEYBOARD);
        return;
    }

    // Handle extended prefix (0xE0)
    if (sc == 0xE0) {
        ext_scancode = true;
        pic_ack(IRQ_KEYBOARD);
        return;
    }
    bool extended = ext_scancode;
    ext_scancode = false;
    
    // Check for ESC key to exit scrollback mode
    if (sc == SCANCODE_ESC && is_in_scrollback_mode()) {
        // Exit scrollback mode immediately
        view_offset = 0;
        is_scrolling = 0;
        refresh_screen();
        pic_ack(IRQ_KEYBOARD);
        return;
    }

    // Arrow key navigation when not in logo mode
    if (extended && !logo_display_active) {
        if (sc == SCANCODE_ARROW_UP) {
            scroll_up();
            pic_ack(IRQ_KEYBOARD);
            return;
        } else if (sc == SCANCODE_ARROW_DOWN) {
            scroll_down();
            pic_ack(IRQ_KEYBOARD);
            return;
        } else if (sc == SCANCODE_PAGE_UP) {
            // Page Up - scroll up 10 lines at once
            for (int i = 0; i < 10; i++) {
                scroll_up();
            }
            pic_ack(IRQ_KEYBOARD);
            return;
        } else if (sc == SCANCODE_PAGE_DOWN) {
            // Page Down - scroll down 10 lines at once
            for (int i = 0; i < 10; i++) {
                scroll_down();
            }
            pic_ack(IRQ_KEYBOARD);
            return;
        }
    }

    // 2) Ubah scancode → karakter sekali saja
    last_scancode = sc;
    char c = 0;
    // Pindahkan logika decode dari keyboard_read_char ke sini:
    if (sc < 0x80) {
        // sama persis seperti di keyboard_read_char, tapi gunakan 'sc'
        if ((sc >= 0x10 && sc <= 0x19) ||
            (sc >= 0x1E && sc <= 0x26) ||
            (sc >= 0x2C && sc <= 0x32)) {
            if (shift_pressed != caps_lock_on)
                c = keyboard_shift_map[sc];
            else
                c = keyboard_scancode_1_to_ascii_map[sc];
        } else {
            c = shift_pressed
                ? keyboard_shift_map[sc]
                : keyboard_scancode_1_to_ascii_map[sc];
        }
    }
    
    // Handle logo display state
    if (logo_display_active) {
        if (c != 0) {  // Any valid keypress
            logo_display_active = 0;
            clear_display();
        }
    } else if (keyboard_state.keyboard_input_on) {
        // 3) Sekali lagi cek karakter valid, then buffer
        if (c) {
            keyboard_state.keyboard_buffer = c;
            keyboard_state.keyboard_input_on = false;
        }
    } else {
        // Normal keyboard handling (when not in logo mode and not buffering)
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
