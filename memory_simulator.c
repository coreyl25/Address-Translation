#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

// Configuration constants
#define PHYSICAL_MEMORY_SIZE (1 << 20)  // 1 MB
#define PAGE_SIZE 256                    // 256 bytes
#define NUM_PHYSICAL_PAGES (PHYSICAL_MEMORY_SIZE / PAGE_SIZE)
#define SEGMENT_TABLE_SIZE 8
#define PAGE_TABLE_SIZE 256

// Segment types
typedef enum {
    CODE_SEGMENT = 0,
    DATA_SEGMENT = 1,
    STACK_SEGMENT = 2,
    HEAP_SEGMENT = 3
} SegmentType;

// Page table entry structure
typedef struct {
    uint32_t frame_number;
    bool valid;
    bool present;
    bool dirty;
    bool referenced;
    uint32_t protection;
    uint32_t last_access;
} PageTableEntry;

// Segment table entry structure
typedef struct {
    uint32_t base;
    uint32_t limit;
    SegmentType type;
    bool valid;
    PageTableEntry *page_table;
    uint32_t num_pages;
} SegmentTableEntry;

// Physical memory structure
typedef struct {
    uint8_t *memory;
    bool *frame_allocated;
    uint32_t *frame_age;
    uint32_t num_frames;
} PhysicalMemory;

// TLB entry structure
typedef struct {
    uint32_t segment_num;
    uint32_t page_num;
    uint32_t frame_num;
    bool valid;
    uint32_t last_used;
} TLBEntry;

// Statistics structure
typedef struct {
    uint32_t tlb_hits;
    uint32_t tlb_misses;
    uint32_t page_faults;
    uint32_t total_accesses;
    uint32_t segmentation_faults;
    uint32_t protection_violations;
} Statistics;

// Global structures
SegmentTableEntry segment_table[SEGMENT_TABLE_SIZE];
PhysicalMemory physical_memory;
TLBEntry tlb[16];
Statistics stats = {0};
uint32_t global_time = 0;

// Function prototypes
void init_physical_memory();
void init_segment_table();
void init_tlb();
int allocate_frame();
void deallocate_frame(uint32_t frame_num);
uint32_t translate_address(uint32_t logical_addr, bool write, bool *fault);
void handle_page_fault(uint32_t segment_num, uint32_t page_num);
int tlb_lookup(uint32_t segment_num, uint32_t page_num);
void tlb_insert(uint32_t segment_num, uint32_t page_num, uint32_t frame_num);
void print_statistics();
uint8_t read_byte(uint32_t logical_addr);
void write_byte(uint32_t logical_addr, uint8_t value);
void create_segment(uint32_t segment_num, uint32_t size, SegmentType type);
void test_memory_operations();

// Initialize physical memory
void init_physical_memory() {
    physical_memory.num_frames = NUM_PHYSICAL_PAGES;
    physical_memory.memory = (uint8_t *)calloc(PHYSICAL_MEMORY_SIZE, sizeof(uint8_t));
    physical_memory.frame_allocated = (bool *)calloc(NUM_PHYSICAL_PAGES, sizeof(bool));
    physical_memory.frame_age = (uint32_t *)calloc(NUM_PHYSICAL_PAGES, sizeof(uint32_t));
    if (!physical_memory.memory || !physical_memory.frame_allocated || !physical_memory.frame_age) {
        fprintf(stderr, "Error: Failed to allocate physical memory\n");
        exit(1);
    }
    printf("Physical memory initialized: %d KB, %d frames\n", 
           PHYSICAL_MEMORY_SIZE / 1024, NUM_PHYSICAL_PAGES);
}

// Initialize segment table
void init_segment_table() {
    for (int i = 0; i < SEGMENT_TABLE_SIZE; i++) {
        segment_table[i].valid = false;
        segment_table[i].page_table = NULL;
        segment_table[i].base = 0;
        segment_table[i].limit = 0;
        segment_table[i].num_pages = 0;
    }
    printf("Segment table initialized with %d entries\n", SEGMENT_TABLE_SIZE);
}

// Initialize TLB
void init_tlb() {
    for (int i = 0; i < 16; i++) {
        tlb[i].valid = false;
        tlb[i].last_used = 0;
    }
    printf("TLB initialized with 16 entries\n");
}

// Allocate a physical frame using FIFO/LRU
int allocate_frame() {
    for (uint32_t i = 0; i < physical_memory.num_frames; i++) {
        if (!physical_memory.frame_allocated[i]) {
            physical_memory.frame_allocated[i] = true;
            physical_memory.frame_age[i] = global_time;
            return i;
        }
    }
    uint32_t oldest_frame = 0;
    uint32_t oldest_time = physical_memory.frame_age[0];
    for (uint32_t i = 1; i < physical_memory.num_frames; i++) {
        if (physical_memory.frame_age[i] < oldest_time) {
            oldest_time = physical_memory.frame_age[i];
            oldest_frame = i;
        }
    }
    physical_memory.frame_age[oldest_frame] = global_time;
    return oldest_frame;
}

// Deallocate a physical frame
void deallocate_frame(uint32_t frame_num) {
    if (frame_num < physical_memory.num_frames) {
        physical_memory.frame_allocated[frame_num] = false;
        physical_memory.frame_age[frame_num] = 0;
    }
}

// Create a segment
void create_segment(uint32_t segment_num, uint32_t size, SegmentType type) {
    if (segment_num >= SEGMENT_TABLE_SIZE) {
        fprintf(stderr, "Error: Invalid segment number %u\n", segment_num);
        return;
    }
    uint32_t num_pages = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    segment_table[segment_num].base = 0;
    segment_table[segment_num].limit = size;
    segment_table[segment_num].type = type;
    segment_table[segment_num].valid = true;
    segment_table[segment_num].num_pages = num_pages;
    segment_table[segment_num].page_table = (PageTableEntry *)calloc(num_pages, sizeof(PageTableEntry));
    if (!segment_table[segment_num].page_table) {
        fprintf(stderr, "Error: Failed to allocate page table for segment %u\n", segment_num);
        exit(1);
    }
    for (uint32_t i = 0; i < num_pages; i++) {
        segment_table[segment_num].page_table[i].valid = false;
        segment_table[segment_num].page_table[i].present = false;
        segment_table[segment_num].page_table[i].dirty = false;
        segment_table[segment_num].page_table[i].referenced = false;
        segment_table[segment_num].page_table[i].frame_number = 0;
        segment_table[segment_num].page_table[i].last_access = 0;
        switch (type) {
            case CODE_SEGMENT:
                segment_table[segment_num].page_table[i].protection = 0x5;
                break;
            case DATA_SEGMENT:
            case HEAP_SEGMENT:
                segment_table[segment_num].page_table[i].protection = 0x6;
                break;
            case STACK_SEGMENT:
                segment_table[segment_num].page_table[i].protection = 0x6;
                break;
        }
    }
    const char *type_names[] = {"CODE", "DATA", "STACK", "HEAP"};
    printf("Created %s segment %u: size=%u bytes, pages=%u\n", 
           type_names[type], segment_num, size, num_pages);
}

// TLB lookup
int tlb_lookup(uint32_t segment_num, uint32_t page_num) {
    for (int i = 0; i < 16; i++) {
        if (tlb[i].valid && tlb[i].segment_num == segment_num && tlb[i].page_num == page_num) {
            tlb[i].last_used = global_time;
            stats.tlb_hits++;
            return tlb[i].frame_num;
        }
    }
    stats.tlb_misses++;
    return -1;
}

// TLB insert
void tlb_insert(uint32_t segment_num, uint32_t page_num, uint32_t frame_num) {
    int lru_index = 0;
    uint32_t lru_time = tlb[0].last_used;
    for (int i = 0; i < 16; i++) {
        if (!tlb[i].valid) {
            lru_index = i;
            break;
        }
        if (tlb[i].last_used < lru_time) {
            lru_time = tlb[i].last_used;
            lru_index = i;
        }
    }
    tlb[lru_index].segment_num = segment_num;
    tlb[lru_index].page_num = page_num;
    tlb[lru_index].frame_num = frame_num;
    tlb[lru_index].valid = true;
    tlb[lru_index].last_used = global_time;
}

// Handle page fault
void handle_page_fault(uint32_t segment_num, uint32_t page_num) {
    stats.page_faults++;
    int frame_num = allocate_frame();
    PageTableEntry *pte = &segment_table[segment_num].page_table[page_num];
    pte->frame_number = frame_num;
    pte->valid = true;
    pte->present = true;
    pte->last_access = global_time;
    tlb_insert(segment_num, page_num, frame_num);
    printf("Page fault handled: seg=%u, page=%u -> frame=%d\n", 
           segment_num, page_num, frame_num);
}

// Translate logical address to physical address
uint32_t translate_address(uint32_t logical_addr, bool write, bool *fault) {
    global_time++;
    stats.total_accesses++;
    *fault = false;
    uint32_t segment_num = (logical_addr >> 17) & 0x7;
    uint32_t segment_offset = logical_addr & 0x1FFFF;
    if (!segment_table[segment_num].valid) {
        stats.segmentation_faults++;
        *fault = true;
        fprintf(stderr, "Segmentation fault: Invalid segment %u\n", segment_num);
        return 0;
    }
    if (segment_offset >= segment_table[segment_num].limit) {
        stats.segmentation_faults++;
        *fault = true;
        fprintf(stderr, "Segmentation fault: Offset %u exceeds limit %u in segment %u\n",
                segment_offset, segment_table[segment_num].limit, segment_num);
        return 0;
    }
    uint32_t page_num = segment_offset / PAGE_SIZE;
    uint32_t page_offset = segment_offset % PAGE_SIZE;
    int frame_num = tlb_lookup(segment_num, page_num);
    if (frame_num == -1) {
        PageTableEntry *pte = &segment_table[segment_num].page_table[page_num];
        if (!pte->valid || !pte->present) {
            handle_page_fault(segment_num, page_num);
            pte = &segment_table[segment_num].page_table[page_num];
        }
        if (write && !(pte->protection & 0x2)) {
            stats.protection_violations++;
            *fault = true;
            fprintf(stderr, "Protection violation: Write to read-only page\n");
            return 0;
        }
        frame_num = pte->frame_number;
        pte->referenced = true;
        pte->last_access = global_time;
        if (write) {
            pte->dirty = true;
        }
        tlb_insert(segment_num, page_num, frame_num);
    }
    uint32_t physical_addr = (frame_num * PAGE_SIZE) + page_offset;
    return physical_addr;
}

// Read a byte from logical address
uint8_t read_byte(uint32_t logical_addr) {
    bool fault;
    uint32_t physical_addr = translate_address(logical_addr, false, &fault);
    if (fault || physical_addr >= PHYSICAL_MEMORY_SIZE) {
        return 0;
    }
    return physical_memory.memory[physical_addr];
}

// Write a byte to logical address
void write_byte(uint32_t logical_addr, uint8_t value) {
    bool fault;
    uint32_t physical_addr = translate_address(logical_addr, true, &fault);
    if (fault || physical_addr >= PHYSICAL_MEMORY_SIZE) {
        return;
    }
    physical_memory.memory[physical_addr] = value;
}

// Print statistics
void print_statistics() {
    printf("\n Memory Management Statistics \n");
    printf("Total memory accesses: %u\n", stats.total_accesses);
    printf("TLB hits: %u\n", stats.tlb_hits);
    printf("TLB misses: %u\n", stats.tlb_misses);
    printf("TLB hit rate: %.2f%%\n", 
           stats.total_accesses > 0 ? (100.0 * stats.tlb_hits / stats.total_accesses) : 0.0);
    printf("Page faults: %u\n", stats.page_faults);
    printf("Segmentation faults: %u\n", stats.segmentation_faults);
    printf("Protection violations: %u\n", stats.protection_violations);
}

// Test memory operations
void test_memory_operations() {
    printf("\n Running Memory Tests \n");
    printf("Test 1: Basic read/write operations\n");
    write_byte(0x00000, 0x42);
    write_byte(0x00001, 0x43);
    printf("Written: 0x42, 0x43\n");
    printf("Read: 0x%02X, 0x%02X\n", read_byte(0x00000), read_byte(0x00001));
    printf("Test 2: Page boundary access\n");
    write_byte(0x000FF, 0xAA);
    write_byte(0x00100, 0xBB);
    printf("Page boundary values: 0x%02X, 0x%02X\n", 
           read_byte(0x000FF), read_byte(0x00100));
    printf("Test 3: Multiple segment access\n");
    write_byte(0x00000, 0x11);
    write_byte(0x20000, 0x22);
    write_byte(0x40000, 0x33);
    printf("Segment values: 0x%02X, 0x%02X, 0x%02X\n",
           read_byte(0x00000), read_byte(0x20000), read_byte(0x40000));
    printf("Test 4: Testing TLB with repeated accesses\n");
    for (int i = 0; i < 100; i++) {
        write_byte(0x00000 + (i % 16), i & 0xFF);
    }
    printf("Completed 100 accesses to same pages\n");
    printf("Test 5: Attempting segment limit violation\n");
    write_byte(0x1FFFF, 0xFF);
    printf("Tests Complete\n");
}

int main() {
    printf("Advanced Segmented, Paged Memory Model Simulator\n");
    init_physical_memory();
    init_segment_table();
    init_tlb();
    printf("\nCreating segments...\n");
    create_segment(0, 65536, CODE_SEGMENT);
    create_segment(1, 32768, DATA_SEGMENT);
    create_segment(2, 16384, STACK_SEGMENT);
    create_segment(3, 32768, HEAP_SEGMENT);
    test_memory_operations();
    print_statistics();
    for (int i = 0; i < SEGMENT_TABLE_SIZE; i++) {
        if (segment_table[i].valid && segment_table[i].page_table) {
            free(segment_table[i].page_table);
        }
    }
    free(physical_memory.memory);
    free(physical_memory.frame_allocated);
    free(physical_memory.frame_age);
    printf("Simulator terminated successfully.\n");
    return 0;
}