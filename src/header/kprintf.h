#ifndef _KPRINTF_H
#define _KPRINTF_H

void kprintf(const char *format, ...);
void kputchar(char c);

/**
 * Clear the entire display and reset cursor position
 */
void clear_display(void);

/**
 * Handle backspace key - erase previous character
 */
void handle_backspace(void);

// Scrollback navigation
void scroll_up(void);
void scroll_down(void);

/**
 * Returns 1 if in scrollback mode
 */
int is_in_scrollback_mode(void);

/** Refresh the screen buffer during scrollback */
void refresh_screen(void);

/* Scrolling state variables */
extern int is_scrolling;
extern int view_offset;

#endif
