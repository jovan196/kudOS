# kudOS ✨
*A handcrafted x86 protected mode operating system built from scratch*

## Overview  
**kudOS** adalah sistem operasi 32-bit yang dibangun dari *ground-up* menggunakan protected mode x86. Proyek ini merupakan implementasi dari konsep-konsep fundamental sistem operasi modern, mulai dari bootloader hingga process management dan scheduler.

### Core System  
- **Protected Mode x86** – 32-bit kernel dengan full hardware access  
- **Higher Half Kernel** – Memory layout optimal untuk kernel-user separation  
- **Global Descriptor Table (GDT)** – Memory segmentation dan privilege management  
- **Interrupt Descriptor Table (IDT)** – Hardware & software interrupt handling  

### Memory Management  
- **Paging System** – Virtual memory dengan 4MB page frames  
- **Memory Manager** – Dynamic frame allocation/deallocation  
- **Process Isolation** – Setiap process memiliki virtual address space terpisah  
- **Kernel-User Space Separation** – Ring 0/Ring 3 privilege level  

### File System  
- **EXT2-IF2130 Edition** – Custom implementation of EXT2 filesystem  
- **CRUD Operations** – Create, Read, Update, Delete files and directories  
- **Directory Tree Structure** – Hierarchical file organization  
- **Block & Inode Management** – Efficient storage allocation  

### Device Drivers  
- **Keyboard Driver** – PS/2 keyboard dengan scancode translation  
- **Text Framebuffer** – 80x25 character display dengan color support  
- **ATA Disk Driver** – Hard disk I/O operations  

### Process & Scheduler  
- **Process Control Block (PCB)** – Complete process state management  
- **Context Switching** – Hardware-assisted task switching  
- **Round-Robin Scheduler** – CPU time allocation algorithm  
- **Process Creation/Termination** – Dynamic process lifecycle management  

## Build Requirements  
- **OS:** Linux (Ubuntu 20.04/22.04 LTS) atau WSL2  
- **Compiler:** GCC cross-compiler for i386  
- **Assembler:** NASM (Netwide Assembler)  
- **Emulator:** QEMU System i386  
- **Debugger:** GDB with remote debugging support  
- **Tools:** GNU Make, genisoimage  

## Contributors

|  NIM   |          Nama          | Kontribusi |
|--------|------------------------|------------|
|13523132|Jonathan Levi           |<ul><li>3.1. Paging</li> <li>4.2. Scheduler</li></ul>|
|13523141|Jovandra Otniel P. S.   |<ul><li>Ch. 0 - Toolchain, Kernel, GDT</li> <li>Ch. 1 - Framebuffer, Interrupt, Driver</li> <li>3.2. User Mode</li> <li>3.3. Shell</li> <li>4.1 Process</li> <li>Debugging kode</li></ul>|
|13523143|Amira Izani             |<ul><li> 2.4. FS: Implementations of EXT2</li> <li>2.5. FS: Initializer</li> <li>2.6. FS: Crud</li></ul>|
|13523150|Benedictus Nelson       |<ul><li>2.3. Volatile & Non-Volatile Memory</li> <li>4.3 Multitasking</li></ul>|
|13523157|Natalia Desiany Nursimin|<ul><li>2.4. FS: Design and Implementations of EXT2</li> <li>2.6. FS: Crud</li> <li>Debugging kode</li></ul>|

> "kudOS to everyone who made it this far!" - kudOS Team

> "It's not a bug, it's a feature!" - kudOS Team

## Build Instructions  
```bash
# Clone repository  
git clone https://github.com/labsister22/os-2025-kudos.git

# Build all components  
make all

# Run in QEMU  
make run  

# Debug mode  
make debug-gdb  
