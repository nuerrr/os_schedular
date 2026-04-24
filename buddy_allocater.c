#include "headers.h"

#define MEM_SIZE 1024
#define MIN_BLK  1
#define LEVELS   10  // 1, 2, 4, ..., 512, 1024

struct node {
    int addr;
    struct node *next;
};

static struct node *free_lists[LEVELS + 1] = {NULL};
static FILE *memlog;

/* Helper functions */
static int blk_size(int lvl) { 
    return MIN_BLK << lvl; 
}

static int level_for(int size) {
    int lvl = 0;
    int min_size = MIN_BLK;
    while (min_size < size && lvl < LEVELS) {
        min_size <<= 1;
        lvl++;
    }
    return lvl;
}

static int buddy_addr(int addr, int lvl) {
    return addr ^ blk_size(lvl);
}

static void add_to_free_list(int lvl, int addr) {
    struct node *new_node = malloc(sizeof(struct node));
    if (!new_node) return;
    
    new_node->addr = addr;
    new_node->next = free_lists[lvl];
    free_lists[lvl] = new_node;
}

/* Interface implementation */
void init_buddy_allocator(void) {
    // Initialize all free lists to NULL
    for (int i = 0; i <= LEVELS; i++) {
        free_lists[i] = NULL;
    }
    
    // Add entire memory to the largest block list
    add_to_free_list(LEVELS, 0);
    
    // Open memory log
    memlog = fopen("memory.log", "w");
    if (!memlog) {
        perror("Failed to open memory.log");
        return;
    }
    
    fprintf(memlog, "#At time x allocated mb bytes for process y from i to j\n");
    fprintf(memlog, "#At time x freed     mb bytes for process y from i to j\n");
    fflush(memlog);
}

static void log_allocation(int time, int size, int pid, int addr) {
    if (memlog) {
        fprintf(memlog, "At time %d allocated %d bytes for process %d from %d to %d\n",
                time, size, pid, addr, addr + size - 1);
        fflush(memlog);
    }
}

static void log_free(int time, int size, int pid, int addr) {
    if (memlog) {
        fprintf(memlog, "At time %d freed %d bytes for process %d from %d to %d\n",
                time, size, pid, addr, addr + size - 1);
        fflush(memlog);
    }
}

int buddy_malloc(int size, int pid, int *alloc_size) {
    if (size <= 0 || size > MEM_SIZE) return -1;
    
    int lvl = level_for(size);
    int current_lvl = lvl;
    
    // Find the smallest free block that's large enough
    while (current_lvl <= LEVELS && !free_lists[current_lvl]) {
        current_lvl++;
    }
    
    if (current_lvl > LEVELS) {
        return -1;  // No suitable block found
    }
    
    // Split blocks until we get to the desired level
    while (current_lvl > lvl) {
        struct node *block = free_lists[current_lvl];
        if (!block) break;
        
        free_lists[current_lvl] = block->next;
        
        current_lvl--;
        int left_addr = block->addr;
        int right_addr = block->addr + blk_size(current_lvl);
        
        free(block);
        add_to_free_list(current_lvl, left_addr);
        add_to_free_list(current_lvl, right_addr);
    }
    
    // Allocate the block
    struct node *block = free_lists[lvl];
    if (!block) return -1;
    
    free_lists[lvl] = block->next;
    int addr = block->addr;
    free(block);
    
    *alloc_size = blk_size(lvl);
    log_allocation(getClk(), *alloc_size, pid, addr);
    return addr;
}

void buddy_free(int addr, int size, int pid) {
    int lvl = 0;
    while (lvl <= LEVELS) {
        // Find the level this block belongs to
        int block_size = blk_size(lvl);
        if (addr % block_size != 0) {
            lvl++;
            continue;
        }
        
        int buddy = buddy_addr(addr, lvl);
        struct node *prev = NULL;
        struct node *curr = free_lists[lvl];
        
        // Look for buddy in free list
        int found = 0;
        while (curr) {
            if (curr->addr == buddy) {
                // Remove buddy from free list
                if (prev) prev->next = curr->next;
                else free_lists[lvl] = curr->next;
                
                free(curr);
                found = 1;
                break;
            }
            prev = curr;
            curr = curr->next;
        }
        
        if (found) {
            // Merge with buddy
            addr = (addr < buddy) ? addr : buddy;
            lvl++;
        } else {
            // No buddy found, add to free list
            add_to_free_list(lvl, addr);
            log_free(getClk(), block_size, pid, addr);
            break;
        }
    }
}

void cleanup_buddy_allocator(void) {
    // Clean up all free lists
    for (int i = 0; i <= LEVELS; i++) {
        struct node *curr = free_lists[i];
        while (curr) {
            struct node *temp = curr;
            curr = curr->next;
            free(temp);
        }
        free_lists[i] = NULL;
    }
    
    // Close log file
    if (memlog) {
        fclose(memlog);
        memlog = NULL;
    }
}