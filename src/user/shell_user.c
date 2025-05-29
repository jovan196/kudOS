#define USER_SPACE  // Define this before including syscall.h

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} cmos_time_t;

typedef struct {
    int pid;
    int state;
    char name[32];
} process_info_t;

// Now include syscall header which will have user-space functions
// Note: In actual implementation, you'd include the syscall header
// but since we can't include headers in user space easily,
// we'll keep the inline syscall implementations here

static inline int write(int fd, const void* buf, size_t count) {
    int ret;
    __asm__ volatile(
        "movl $4, %%eax\n"
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "movl %3, %%edx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(fd), "m"(buf), "m"(count)
        : "eax", "ebx", "ecx", "edx"
    );
    return ret;
}

static inline int read(int fd, void* buf, size_t count) {
    int ret;
    __asm__ volatile(
        "movl $3, %%eax\n"
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "movl %3, %%edx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(fd), "m"(buf), "m"(count)
        : "eax", "ebx", "ecx", "edx"
    );
    return ret;
}

static inline void exit(int status) {
    __asm__ volatile(
        "movl $1, %%eax\n"
        "movl %0, %%ebx\n"
        "int $0x80\n"
        :
        : "m"(status)
        : "eax", "ebx"
    );
}

static inline int exec(const char* program) {
    int ret;
    __asm__ volatile(
        "movl $111, %%eax\n"
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(program)
        : "eax", "ebx"
    );
    return ret;
}

static inline int kill_process(int pid) {
    int ret;
    __asm__ volatile(
        "movl $37, %%eax\n"
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(pid)
        : "eax", "ebx"
    );
    return ret;
}

static inline int ps(process_info_t* info, int max_count) {
    int ret;
    __asm__ volatile(
        "movl $112, %%eax\n"
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(info), "m"(max_count)
        : "eax", "ebx", "ecx"
    );
    return ret;
}

static inline int get_time(cmos_time_t* time) {
    int ret;
    __asm__ volatile(
        "movl $113, %%eax\n"
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(time)
        : "eax", "ebx"
    );
    return ret;
}

static inline int clear_screen(void) {
    int ret;
    __asm__ volatile(
        "movl $106, %%eax\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        :
        : "eax"
    );
    return ret;
}

static int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(unsigned char*)s1 - *(unsigned char*)s2;
}

static int strncmp(const char* s1, const char* s2, size_t n) {
    while (n-- && *s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    if (n == (size_t)-1) return 0;
    return *(unsigned char*)s1 - *(unsigned char*)s2;
}

static int atoi(const char* str) {
    int result = 0;
    int sign = 1;
    
    while (*str == ' ') str++;
    
    if (*str == '-') {
        sign = -1;
        str++;
    } else if (*str == '+') {
        str++;
    }
    
    while (*str >= '0' && *str <= '9') {
        result = result * 10 + (*str - '0');
        str++;
    }
    
    return sign * result;
}

static void itoa(int value, char* str) {
    if (value == 0) {
        str[0] = '0';
        str[1] = '\0';
        return;
    }
    
    int i = 0;
    int is_negative = 0;
    
    if (value < 0) {
        is_negative = 1;
        value = -value;
    }
    
    while (value > 0) {
        str[i++] = (value % 10) + '0';
        value /= 10;
    }
    
    if (is_negative) {
        str[i++] = '-';
    }
    
    str[i] = '\0';
    
    for (int j = 0; j < i / 2; j++) {
        char temp = str[j];
        str[j] = str[i - 1 - j];
        str[i - 1 - j] = temp;
    }
}

int main(void) {
    char buffer[256];
    
    write(1, "=== kudOS Multitasking Shell ===\n", 34);
    write(1, "Running in Ring 3 (User Mode)\n", 31);
    write(1, "Multitasking features available!\n", 33);
    write(1, "Type 'help' for available commands\n\n", 37);
    
    while (1) {
        write(1, "user@kudOS> ", 12);
        
        int len = read(0, buffer, sizeof(buffer));
        if (len <= 0) continue;
        
        if (buffer[len-1] == '\n') {
            buffer[len-1] = '\0';
            len--;
        }
        
        if (strcmp(buffer, "help") == 0) {
            write(1, "Available commands:\n", 20);
            write(1, "  help                     - Show this help\n", 43);
            write(1, "  hello                    - Print hello message\n", 48);
            write(1, "  uname                    - Show system info\n", 45);
            write(1, "  ps                       - List processes\n", 42);
            write(1, "  kill <pid>               - Terminate process\n", 46);
            write(1, "  exec <program>           - Execute program\n", 43);
            write(1, "  time                     - Show current time\n", 45);
            write(1, "  clock                    - Start clock program\n", 47);
            write(1, "  clear                    - Clear screen\n", 40);
            write(1, "  exit                     - Exit shell\n", 38);
            
        } else if (strcmp(buffer, "ps") == 0) {
            process_info_t processes[32];
            int count = ps(processes, 32);
            
            write(1, "\nProcess List:\n", 14);
            write(1, "PID  Name           State\n", 26);
            write(1, "---  -----------    -----\n", 26);
            
            for (int i = 0; i < count; i++) {
                char line[128];
                char pid_str[16];
                char state_str[16];
                
                itoa(processes[i].pid, pid_str);
                itoa(processes[i].state, state_str);
                
                int pos = 0;
                
                for (int j = 0; pid_str[j]; j++) line[pos++] = pid_str[j];
                for (int j = 0; j < (4 - (pos % 4)); j++) line[pos++] = ' ';
                
                for (int j = 0; j < 12 && processes[i].name[j]; j++) {
                    line[pos++] = processes[i].name[j];
                }
                for (int j = 0; j < (16 - (pos % 16)); j++) line[pos++] = ' ';
                
                for (int j = 0; state_str[j]; j++) line[pos++] = state_str[j];
                line[pos++] = '\n';
                line[pos] = '\0';
                
                write(1, line, pos);
            }
            write(1, "\n", 1);
            
        } else if (strncmp(buffer, "kill ", 5) == 0) {
            int pid = atoi(buffer + 5);
            if (kill_process(pid) == 0) {
                write(1, "Process terminated\n", 19);
            } else {
                write(1, "Failed to terminate process\n", 28);
            }
            
        } else if (strncmp(buffer, "exec ", 5) == 0) {
            char *program = buffer + 5;
            int result = exec(program);
            if (result > 0) {
                write(1, "Started process with PID: ", 26);
                char pid_str[16];
                itoa(result, pid_str);
                write(1, pid_str, 16);
                write(1, "\n", 1);
            } else {
                write(1, "Failed to execute program\n", 26);
            }
            
        } else if (strcmp(buffer, "time") == 0) {
            cmos_time_t current_time;
            if (get_time(&current_time) == 0) {
                write(1, "Current time: ", 14);
                
                char time_str[32];
                int pos = 0;
                
                time_str[pos++] = '0' + (current_time.hours / 10);
                time_str[pos++] = '0' + (current_time.hours % 10);
                time_str[pos++] = ':';
                time_str[pos++] = '0' + (current_time.minutes / 10);
                time_str[pos++] = '0' + (current_time.minutes % 10);
                time_str[pos++] = ':';
                time_str[pos++] = '0' + (current_time.seconds / 10);
                time_str[pos++] = '0' + (current_time.seconds % 10);
                time_str[pos++] = ' ';
                time_str[pos++] = '0' + (current_time.day / 10);
                time_str[pos++] = '0' + (current_time.day % 10);
                time_str[pos++] = '/';
                time_str[pos++] = '0' + (current_time.month / 10);
                time_str[pos++] = '0' + (current_time.month % 10);
                time_str[pos++] = '/';
                time_str[pos++] = '2';
                time_str[pos++] = '0';
                time_str[pos++] = '0' + (current_time.year / 10);
                time_str[pos++] = '0' + (current_time.year % 10);
                time_str[pos++] = '\n';
                time_str[pos] = '\0';
                
                write(1, time_str, pos);
            } else {
                write(1, "Failed to get time\n", 19);
            }
            
        } else if (strcmp(buffer, "clock") == 0) {
            write(1, "Starting clock program...\n", 26);
            int pid = exec("clock");
            if (pid > 0) {
                write(1, "Clock started with PID: ", 24);
                char pid_str[16];
                itoa(pid, pid_str);
                write(1, pid_str, 16);
                write(1, "\nClock running in background...\n", 32);
            } else {
                write(1, "Failed to start clock\n", 22);
            }
            
        } else if (strcmp(buffer, "hello") == 0) {
            write(1, "Hello from multitasking user mode!\n", 36);
            
        } else if (strcmp(buffer, "uname") == 0) {
            write(1, "kudOS v1.0 - Multitasking Operating System\n", 44);
            write(1, "Features: Process Management, Scheduler, CMOS Clock\n", 52);
            
        } else if (strcmp(buffer, "clear") == 0) {
            clear_screen();
            
        } else if (strcmp(buffer, "exit") == 0) {
            write(1, "Exiting user shell...\n", 22);
            exit(0);
            
        } else if (buffer[0] != '\0') {
            write(1, "Unknown command: ", 17);
            write(1, buffer, len);
            write(1, "\nType 'help' for available commands\n", 36);
        }
    }
    
    return 0;
}