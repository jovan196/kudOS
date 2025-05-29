#include "../header/stdlib/string.h"

int syscall(int num, int arg1, int arg2);

// syscall constants (harus sama dengan syscall di kernel)
#define SYSCALL_CONSOLE_WRITE 100
#define SYSCALL_GET_TIME_RTC 103

void delay()
{
    for (int i = 0; i < 100000000; i++)
    {
        __asm__ volatile("nop");
    }
}

int get_time(int type)
{
    return syscall(SYSCALL_GET_TIME_RTC, type, 0);
}

// Implementasi syscall usermode (x86, int 0x30)
int syscall(int num, int arg1, int arg2)
{
    int ret;
    __asm__ volatile(
        "int $0x30"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2)
        : "memory");
    return ret;
}

int main()
{
    while (1)
    {
        int hour = get_time(4);
        int min = get_time(2);
        int sec = get_time(0);

        char buffer[32];
        int idx = 0;
        buffer[idx++] = 'T';
        buffer[idx++] = 'i';
        buffer[idx++] = 'm';
        buffer[idx++] = 'e';
        buffer[idx++] = ':';
        buffer[idx++] = ' ';
        buffer[idx++] = '0' + hour / 10;
        buffer[idx++] = '0' + hour % 10;
        buffer[idx++] = ':';
        buffer[idx++] = '0' + min / 10;
        buffer[idx++] = '0' + min % 10;
        buffer[idx++] = ':';
        buffer[idx++] = '0' + sec / 10;
        buffer[idx++] = '0' + sec % 10;
        buffer[idx++] = '\n';
        buffer[idx++] = '\0';

        syscall(SYSCALL_CONSOLE_WRITE, (int)buffer, 15);
        delay();
    }

    return 0;
}
