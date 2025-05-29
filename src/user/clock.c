#include <stdint.h>

typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} cmos_time_t;

static inline int get_time(cmos_time_t* time) {
    int ret;
    __asm__ volatile(
        "movl $16, %%eax\n"
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(time)
        : "eax", "ebx"
    );
    return ret;
}

static void display_time_at_position(int row, int col, cmos_time_t* time) {
    char* vga = (char*)0xB8000;
    int pos = (row * 80 + col) * 2;
    
    char time_str[9];
    time_str[0] = '0' + (time->hours / 10);
    time_str[1] = '0' + (time->hours % 10);
    time_str[2] = ':';
    time_str[3] = '0' + (time->minutes / 10);
    time_str[4] = '0' + (time->minutes % 10);
    time_str[5] = ':';
    time_str[6] = '0' + (time->seconds / 10);
    time_str[7] = '0' + (time->seconds % 10);
    time_str[8] = '\0';
    
    for (int i = 0; i < 8; i++) {
        vga[pos + i * 2] = time_str[i];
        vga[pos + i * 2 + 1] = 0x0E;
    }
}

int main(void) {
    cmos_time_t current_time;
    
    while (1) {
        if (get_time(&current_time) == 0) {
            display_time_at_position(24, 70, &current_time);
        }
        
        for (volatile int i = 0; i < 10000000; i++);
    }
    
    return 0;
}