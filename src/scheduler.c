#include "header/scheduler.h"
#include "header/portio.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/paging.h"
#include "header/process.h"

#define MAX_TASKS       MAX_PROCESSES
#define IRQ_TIMER       0
#define PIT_CMD_REG     0x43
#define PIT_CH0_DATA    0x40
#define PIT_COUNT       (1193182u/1000u)
#define PIT_CMD_VALUE   ((0b0)|(0b011<<1)|(0b11<<4)|(0b00<<6))

extern void timer_isr_asm(void);
extern void process_context_switch(void);

static int _last_idx = -1;

static void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    out(PIT_CMD_REG, PIT_CMD_VALUE);
    out(PIT_CH0_DATA, (uint8_t)(PIT_COUNT & 0xFF));
    out(PIT_CH0_DATA, (uint8_t)((PIT_COUNT>>8)&0xFF));
    out(PIC1_DATA, in(PIC1_DATA) & ~(1u<<IRQ_TIMER));
}

void scheduler_init(void) {
    set_interrupt_gate(PIC1_OFFSET+IRQ_TIMER, timer_isr_asm, 0);
    activate_timer_interrupt();
    __asm__ volatile("sti");
}

void timer_isr(/*struct InterruptFrame* frame*/) {
    pic_ack(IRQ_TIMER);
    scheduler_switch_to_next_process();
}

void scheduler_switch_to_next_process(void) {
    int next = -1;
    // cari next ready
    for (int i = 1; i <= MAX_TASKS; i++) {
        int idx = (_last_idx + i) % MAX_TASKS;
        process_t *p = process_table[idx];
        if (p && p->state==PROCESS_READY) { next = idx; break; }
    }
    if (next<0 || next==_last_idx) return;  // nothing to switch

    // simpan prev & pilih next
    process_t *prev = current_process;
    process_t *pnext = process_table[next];
    pnext->state = PROCESS_RUNNING;
    current_process = pnext;
    _last_idx = next;

    // ganti page directory
    paging_switch_physical(pnext->pd_phys_base);

    if (!prev) {
        // pertama kali → langsung user‐mode launch
        process_launch_user(pnext);
    } else {
        // simpan context prev lalu restore next
        process_context_switch();
    }
    // tidak pernah kembali ke sini
    while(1) __asm__ volatile("hlt");
}