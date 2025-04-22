#ifndef _UTILITY_H
#define _UTILITY_H

/**
 * Delay execution for approximate number of milliseconds
 * This uses busy-waiting and is not very accurate
 */
void delay_ms(unsigned int ms);

/**
 * Clear the screen and reset cursor position
 */
void clear_screen(void);

#endif
