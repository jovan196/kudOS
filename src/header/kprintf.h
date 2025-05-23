#ifndef _KPRINTF_H
#define _KPRINTF_H

void printf(const char *format, ...);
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

#endif
