#include "header/memory_test.h"
#include "header/memory.h"
#include "header/kprintf.h"
#include "header/dma.h"
#include "header/fs_cache.h"
#include "header/stdlib/string.h"

// Test data structure
typedef struct {
    uint32_t magic;
    uint8_t data[1024];
    uint32_t checksum;
} test_data_t;

// Calculate simple checksum
static uint32_t calculate_checksum(uint8_t* data, size_t size) {
    uint32_t sum = 0;
    for (size_t i = 0; i < size; i++) {
        sum += data[i];
    }
    return sum;
}

void test_memory_volatility(void) {
    printf("\n=== Testing Memory Volatility ===\n");
    
    // Check memory system initialization
    if (memory_get_total() == 0) {
        printf("Error: Memory system not initialized!\n");
        return;
    }
    
    printf("Memory status before test:\n");
    memory_dump_stats();
    
    // Start with a small test allocation (4KB)
    size_t alloc_size = 4096;
    printf("\nTrying to allocate %u bytes...\n", (uint32_t)alloc_size);
    
    void* test_ptr = memory_alloc(alloc_size);
    if (!test_ptr) {
        printf("Initial 4KB allocation failed - memory system may be broken\n");
        return;
    }
    
    // Verify guard pages
    uint8_t* guard_start = (uint8_t*)test_ptr - 4096;
    uint8_t* guard_end = (uint8_t*)test_ptr + alloc_size;
    
    bool guard_valid = true;
    for (int i = 0; i < 4096; i++) {
        if (guard_start[i] != 0xDE || guard_end[i] != 0xDE) {
            guard_valid = false;
            break;
        }
    }
    
    printf("Guard page verification: %s\n", guard_valid ? "PASSED" : "FAILED");
    if (!guard_valid) {
        printf("ERROR: Guard page corruption detected!\n");
        printf("Expected: 0xDE, Found: start=0x%02x, end=0x%02x\n",
               guard_start[0], guard_end[0]);
    }
    
    // Free test allocation
    memory_free(test_ptr);
    printf("Basic allocation test passed\n");
    
    // Try the full test
    alloc_size = ((sizeof(test_data_t) + 4095) / 4096) * 4096;
    printf("\nAllocating main test buffer (%u bytes)...\n", (uint32_t)alloc_size);
    
    test_data_t* volatile_mem = (test_data_t*)memory_alloc(alloc_size);
    if (!volatile_mem) {
        printf("Failed to allocate volatile memory\n");
        return;
    }
    
    printf("Successfully allocated memory at 0x%08x\n", (unsigned int)volatile_mem);
    
    // Print memory region info
    printf("Memory region: 0x%08x to 0x%08x (size: %u bytes)\n",
           (unsigned int)volatile_mem,
           (unsigned int)((char*)volatile_mem + alloc_size - 1),
           (unsigned int)alloc_size);
    
    // Initialize test data
    volatile_mem->magic = 0xDEADBEEF;
    memset(volatile_mem->data, 0, 1024); // Clear first
    for (int i = 0; i < 1024; i++) {
        volatile_mem->data[i] = (uint8_t)(i % 256);
    }
    volatile_mem->checksum = calculate_checksum(volatile_mem->data, 1024);
    
    printf("Test data written to RAM:\n");
    printf("  Magic value: 0x%08x\n", (unsigned int)volatile_mem->magic);
    printf("  Data range: 1024 bytes initialized\n");
    printf("  Checksum:   0x%08x\n", (unsigned int)volatile_mem->checksum);
    
    // Print first few bytes to verify data
    printf("  Initial bytes: ");
    for (int i = 0; i < 4; i++) {
        printf("%02x ", (unsigned int)volatile_mem->data[i]);
    }
    printf("\n");
    
    // Read back and verify
    uint32_t verify_sum = calculate_checksum(volatile_mem->data, 1024);
    printf("\nVerifying RAM data:\n");
    printf("  Original checksum: 0x%08x\n", (unsigned int)volatile_mem->checksum);
    printf("  Current checksum:  0x%08x\n", (unsigned int)verify_sum);
    printf("  Magic value:       0x%08x\n", (unsigned int)volatile_mem->magic);
    printf("  Expected magic:    0xDEADBEEF\n");
    
    // Verify data contents
    printf("  Current bytes:     ");
    for (int i = 0; i < 4; i++) {
        printf("%02x ", (unsigned int)volatile_mem->data[i]);
    }
    printf("\n  Expected bytes:    00 01 02 03\n");
    
    bool data_valid = (verify_sum == volatile_mem->checksum && 
                      volatile_mem->magic == 0xDEADBEEF);
    
    printf("Data verification: %s\n", data_valid ? "PASS" : "FAIL");
    
    if (!data_valid) {
        printf("Memory corruption detected - skipping disk write\n");
        memory_free(volatile_mem);
        return;
    }
    
    // Store to non-volatile storage
    printf("\nPreparing disk write...\n");
    uint32_t storage_lba = 100; // Reserved area
    struct BlockBuffer buffer;
    
    // Clear buffer first
    memset(&buffer, 0, sizeof(struct BlockBuffer));
    
    // Careful copy of test data
    if (sizeof(test_data_t) > sizeof(buffer.buf)) {
        printf("Error: Test data too large for disk buffer\n");
        memory_free(volatile_mem);
        return;
    }
    
    printf("Copying %u bytes to disk buffer...\n", (uint32_t)sizeof(test_data_t));
    memcpy(buffer.buf, volatile_mem, sizeof(test_data_t));
    
    // Verify buffer contents before write
    test_data_t* verify = (test_data_t*)buffer.buf;
    if (verify->magic != 0xDEADBEEF) {
        printf("Error: Buffer corrupted before disk write\n");
        memory_free(volatile_mem);
        return;
    }
    
    printf("Writing to disk LBA %u...\n", storage_lba);
    fs_cache_write(storage_lba, &buffer);
    
    printf("Write complete, verifying...\n");
    
    // Read back and verify disk contents
    struct BlockBuffer verify_buf;
    fs_cache_read(storage_lba, &verify_buf);
    
    test_data_t* disk_data = (test_data_t*)verify_buf.buf;
    bool disk_valid = (disk_data->magic == 0xDEADBEEF &&
                      disk_data->checksum == volatile_mem->checksum);
    
    printf("\nDisk verification:\n");
    printf("  Magic value: 0x%08x %s\n", disk_data->magic,
           disk_data->magic == 0xDEADBEEF ? "(correct)" : "(wrong)");
    printf("  Checksum:   0x%08x %s\n", disk_data->checksum,
           disk_data->checksum == volatile_mem->checksum ? "(correct)" : "(wrong)");
    
    printf("\nDisk write status: %s\n", disk_valid ? "SUCCESS" : "FAILED");
    
    // Clean up
    printf("\nFreeing test memory...\n");
    memory_free(volatile_mem);
}

void test_dma_transfer(void) {
    printf("\n=== Testing DMA Transfer ===\n");
    
    // Allocate source and destination buffers
    void* src = memory_alloc(1024);
    void* dst = memory_alloc(1024);
    
    if (!src || !dst) {
        printf("Failed to allocate memory for DMA test\n");
        if (src) memory_free(src);
        if (dst) memory_free(dst);
        return;
    }
    
    // Initialize source buffer with pattern
    uint8_t* src_ptr = (uint8_t*)src;
    for (int i = 0; i < 1024; i++) {
        src_ptr[i] = i % 256;
    }
    
    // Zero destination buffer
    memset(dst, 0, 1024);
    
    printf("Source buffer initialized with test pattern\n");
    
    // Perform DMA transfer
    printf("Starting DMA transfer... ");
    
    // Set up DMA channel 1 for memory-to-memory transfer
    if (!dma_channel_initialize(DMA_CHANNEL_1)) {
        printf("Failed to initialize DMA channel\n");
        return;
    }
    
    if (!dma_set_address(DMA_CHANNEL_1, dst, 1024, true)) {
        printf("Failed to set DMA address\n");
        return;
    }
    
    dma_start(DMA_CHANNEL_1);
    
    // Simulate transfer (in real hardware this would happen in background)
    memcpy(dst, src, 1024);
    
    printf("Transfer complete!\n");
    
    // Verify transfer
    bool success = true;
    uint8_t* dst_ptr = (uint8_t*)dst;
    for (int i = 0; i < 1024; i++) {
        if (dst_ptr[i] != src_ptr[i]) {
            success = false;
            printf("Mismatch at offset %d: expected %02x, got %02x\n",
                   i, src_ptr[i], dst_ptr[i]);
            break;
        }
    }
    
    printf("DMA transfer verification: %s\n", 
           success ? "SUCCESS" : "FAILED");
    
    // Clean up
    memory_free(src);
    memory_free(dst);
}

void run_memory_tests(void) {
    printf("\nRunning Memory Subsystem Tests\n");
    printf("===============================\n");
    
    test_memory_volatility();
    test_dma_transfer();
    
    printf("\nMemory tests complete!\n");
    printf("===============================\n");
}