Can you help me implement scheduler (task scheduler, context switch, test: single process)

4.2. Scheduler
    4.2.1. Task Scheduler
        4.2.1.1. IRQ0 - Timer Interrupt & Scheduler Initialization
        4.2.1.2. Scheduling Algorithm
    4.2.2. Context Switch
        4.2.2.1. CPU Register
        4.2.2.2. Virtual Address Space & Process
    4.2.3. Test: Single Process

4.2.1. Task Scheduler
Task Scheduler bertugas untuk memilih process yang akan dijalankan selanjutnya. Dengan mengganti eksekusi process terus menerus, kernel akan memenuhi sifat Concurrency dan memberikan ilusi Multitasking.

Karena tipe task scheduler yang diimplementasikan adalah Preemptive Scheduler, diperlukan untuk melakukan konfigurasi Programmable Interrupt Controller (PIC) terlebih dahulu agar mengirimkan timer interrupt secara periodik. IRQ0 - Timer Interrupt & Scheduler Initialization akan mengimplementasikan hal tersebut dan menginisiasi scheduler.

Setelah timer interrupt secara periodik mengirimkan interrupt kepada kernel, scheduler akan menjalankan Scheduling Algorithm untuk menentukan process baru yang harus dijalankan.


4.2.1.1. IRQ0 - Timer Interrupt & Scheduler Initialization
Timer interrupt akan dinyalakan menggunakan port I/O ke IRQ0. Tambahkan kode berikut untuk melakukan konfigurasi 8259 PIC agar mengirimkan timer interrupt secara periodik pada IRQ0.

```
#define PIT_MAX_FREQUENCY   1193182
#define PIT_TIMER_FREQUENCY 1000
#define PIT_TIMER_COUNTER   (PIT_MAX_FREQUENCY / PIT_TIMER_FREQUENCY)

#define PIT_COMMAND_REGISTER_PIO          0x43
#define PIT_COMMAND_VALUE_BINARY_MODE     0b0
#define PIT_COMMAND_VALUE_OPR_SQUARE_WAVE (0b011 << 1)
#define PIT_COMMAND_VALUE_ACC_LOHIBYTE    (0b11  << 4)
#define PIT_COMMAND_VALUE_CHANNEL         (0b00  << 6) 
#define PIT_COMMAND_VALUE (PIT_COMMAND_VALUE_BINARY_MODE | PIT_COMMAND_VALUE_OPR_SQUARE_WAVE | PIT_COMMAND_VALUE_ACC_LOHIBYTE | PIT_COMMAND_VALUE_CHANNEL)

#define PIT_CHANNEL_0_DATA_PIO 0x40

void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) (pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t) ((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}
```

Kode diatas akan menggunakan frekuensi default PIT_TIMER_FREQUENCY yang bernilai 1000 Hz. Ganti macro tersebut jika ingin menaikkan atau menurunkan frekuensi timer interrupt. Perlu diingat jika frekuensi terlalu tinggi, eksekusi program mungkin akan menjadi lambat.

Sama seperti IRQ lain seperti IRQ1 - Keyboard Controller dari PIC, pastikan untuk melakukan PIC ACK setiap IRQ0 yang datang dari timer interrupt jika menyalakannya. Jika tidak interrupt lain akan terblokir hingga IRQ0 dikirim ACK.


Tambahkan semua inisiasi yang diperlukan scheduler untuk berjalan pada scheduler_init() yang nantinya akan dipanggil oleh kernel. Inisiasi tersebut akan dipanggil sekali sebelum “loop” scheduler dijalankan.


4.2.1.2. Scheduling Algorithm
Terdapat berbagai macam Scheduling Algorithm yang memiliki kelebihan dan kekurangan masing-masing. Task scheduler yang akan diimplementasikan tentunya membutuhkan setidaknya satu scheduling algorithm yang memilih process selanjutnya yang dijalankan.

Beberapa contoh preemptive scheduling algorithm yang dapat diimplementasikan adalah:  
* Round Robin
* Priority Scheduling

Implementasikan setidaknya satu scheduling algorithm pada task scheduler sistem operasi. Fungsi `scheduler_switch_to_next_process()` akan menggunakan scheduling algorithm untuk memilih dan mengganti process lama dengan yang baru untuk dieksekusi.


Nantinya `scheduler_switch_to_next_process()` akan menggunakan scheduling algorithm dan Context Switch untuk berpindah ke process selanjutnya. Kernel akan memanggil fungsi ini secara periodik dengan timer interrupt sehingga sistem operasi akan berganti process secara periodik, sesuai dengan konsep preemptive scheduler.


4.2.2. Context Switch 
Context Switch akan menyimpan dan mengganti semua informasi yang diperlukan untuk menjalankan task yang baru. Penggantian data pada context switch harus tepat dan tidak ada yang terlewat agar eksekusi setiap process tidak hancur.

Dari semua bagian Process dan Scheduler, bagian ini adalah satu-satunya yang memiliki Portability yang sangat rendah. Hal ini disebabkan oleh manipulasi CPU register yang sangat dependen dengan arsitektur CPU dan diabstraksikan oleh high-level programming language. 

Oleh karena itu, implementasi context switch penggantian CPU Register akan ditulis dalam bahasa assembly x86. Hanya pada bagian ini yang perlu menggunakan assembly, operasi penggantian Virtual Address Space & Process dapat dilakukan pada kode C.


Metode yang akan digunakan pada Context Switch ini sama persis dengan yang digunakan User Mode `kernel_execute_user_program()` yaitu manipulasi call stack dan instruksi `iret`.


4.2.2.1. CPU Register
Seperti yang ditekankan pada bagian sebelumnya, context switching untuk CPU register membutuhkan assembly x86. Sangat disarankan untuk membaca ulang assembly x86, x86 Calling Convention - cdecl, dan Compiler Explorer - C Calling Convention Example. 

Fungsi yang akan dibuat pada assembly bernama `process_context_switch()`, function signature tersedia pada header scheduler yang ada pada ch4/2 - Scheduler/scheduler.h

Menekankan sekali lagi, operasi ini akan sangat mirip dengan kernel_execute_user_program() yang ada pada User Mode yang menggunakan iret dan manipulasi call stack yang digambarkan pada x86: Handling Intra & Inter Privilege Interrupt.


Garis besar yang akan dilakukan `process_context_switch()` adalah:
1. Sebelum melakukan semuanya, simpan base address function argument `ctx`
2. Lanjutkan dengan setup `iret` stack dengan push
3. Load semua register dari `ctx`
4. Cleanup operasi register yang tersisa jika ada
5. Lakukan jump ke process dengan `iret`

```
glext2
```

Untuk kali ini, implementasi assembly context switch sudah diberikan pada context-switch.s di bawah ini:
```
global process_context_switch

; Load struct Context (CPU GP-register) then jump
; Function Signature: void process_context_switch(struct Context ctx);
process_context_switch:
    ; Using iret (return instruction for interrupt) technique for privilege change
    lea  ecx, [esp + 0x04] ; Save the base address for struct Context ctx


    ; Using iret (return instruction for interrupt) technique for privilege change
    ; Stack values will be loaded into these register:
    ; [esp] -> eip, [esp+4] -> cs, [esp+8] -> eflags, [] -> user esp, [] -> user ss
    push 0x23 ; Stack segment selector (GDT_USER_DATA_SELECTOR), user privilege
    mov  eax, [ecx + 0xc] 
    ; mov  eax, esp
    ; add  eax, 0x400000 - 4
    push eax ; User space stack pointer (esp)
    mov  eax, [ecx + 0x34]
    push eax    ; eflags register state, when jump inside user program
    mov  eax, 0x18 | 0x3
    push eax ; Code segment selector (GDT_USER_CODE_SELECTOR), user privilege
    mov  eax, [ecx + 0x30]
    push eax ; eip register to jump back

    ; Segment registers
    mov ds, [ecx + 0x2c] 
    mov es, [ecx + 0x28]
    mov fs, [ecx + 0x24]
    mov gs, [ecx + 0x20]

    mov ebp, [ecx + 0x8]

    ; General registers
    mov edx, [ecx + 0x14]
    mov ebx, [ecx + 0x10]

    ; Index registers
    mov esi, [ecx + 0x4] 
    mov edi, [ecx + 0]

    ; cr3
    ; mov eax, [ecx + 0x38]
    ; push eax
    ; call 0xc01047dc
;     cmp eax, 0xC0000000
;     jg cre
;     sub eax, 0xC0000000

; cre:
;     mov cr3, eax

    mov eax, [ecx + 0x14] ; eax, pushed after cr3 because we used it to hold page_directory_virtual_address
    mov ecx, [ecx + 0x18] ; ecx, goes last because we used it to hold ctx


    iret
```

Tidak langsung berhubungan dengan bagian ini, tetapi ketika menulis assembly perlu menyelesaikan permasalahan yang disembunyikan compiler yaitu Register Allocation. Tidak seperti pada bahasa tingkat tinggi, instruksi assembly hanya dapat memanipulasi register dan memory dengan aturan tertentu. 

Operasi seperti menulis ke memory tertentu mungkin membutuhkan intermediate register yang terbatas. Variabel pada bahasa C mungkin disimpan pada CPU register atau memory. Disinilah tantangan untuk menentukan register dan memory mana yang merepresentasikan sebuah variabel.


4.2.2.2. Virtual Address Space & Process
Berbeda dengan CPU Register, untuk mengganti virtual address space cukup untuk mengganti register CR3 yang membawa physical address dari page directory yang akan digunakan. Pada Process Creation - Load Executable telah melakukan penggantian virtual address space untuk sementara. Operasi yang sama akan digunakan lagi pada bagian ini.

Karena process merupakan konsep pada sistem operasi, definisi pergantian process akan berbeda-beda antar sistem operasi. Sesuaikan protokol pergantian process dengan kebutuhan.

Implementasikan rangkaian pergantian process pada `scheduler_switch_to_next_process()` yang memilih process selanjutnya dan melakukan rangkaian context switch.


Bagian Test: Single Process akan menguji hasil Process, Task Scheduler, dan Context Switch. Ketiga bagian tersebut akan dirangkai sebagai preemptive task scheduler yang menjalankan single process. Multitasking akan menambahkan layanan kernel dan program tambahan.


4.2.3. Test: Single Process
Gunakan kernel setup berikut untuk menguji apakah implementasi scheduler dapat melakukan lompatan pertama dan melakukan eksekusi user program secara normal seperti Chapter 2 (Filesystem: EXT2)

kernel.c:
```
void kernel_setup(void) {
    load_gdt(&_gdt_gdtr);
    pic_remap();
    initialize_idt();
    activate_keyboard_interrupt();
    framebuffer_clear();
    framebuffer_set_cursor(0, 0);
    initialize_filesystem_ext2();
    gdt_install_tss();
    set_tss_register();

    // Write shell into memory
    struct EXT2DriverRequest request = {
        .buf                   = (uint8_t*) 0,
        .name                  = "shell",
        .inode                 = 1,
        .buffer_size           = 0x100000,
        .name_len              = 5,
    };

    // Set TSS.esp0 for interprivilege interrupt
    set_tss_kernel_current_stack();

    // Create init process and execute it
    process_create_user_process(request);
    scheduler_init();
    scheduler_switch_to_next_process();
}
```

Seharusnya ketika dijalankan shell berjalan normal layaknya Chapter 3 (Paging, User Mode, Shell). Pada titik ini meskipun timer interrupt berjalan, kernel tidak melakukan apapun setiap kali ada IRQ0 - Timer Interrupt masuk selain PIC ACK.

Setelah itu, tambahkan operasi context saving & context switching pada interrupt handler IRQ0 agar operasi pergantian process & context switching berjalan setiap kali ada timer interrupt. Jalankan dan biarkan sistem operasi berjalan lebih dari 10 detik, pastikan tidak ada error aneh.


Pastikan bagian ini berjalan normal terlebih dahulu sebelum melanjutkan ke Multitasking. Testing diatas akan menguji apakah implementasi sesuai ekspektasi dan stabilitasnya.