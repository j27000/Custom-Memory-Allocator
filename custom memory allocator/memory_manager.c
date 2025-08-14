/*
 * CS 551 Project "Memory manager".
 * This file needs to be turned in.    
 */

#include "memory_manager.h"
#include <stdint.h> 
#include <stdbool.h>
static STRU_MEM_LIST * mem_pool = NULL;

void mem_mngr_print_snapshot(void)
{
    STRU_MEM_LIST * mem_list = NULL;

    printf("============== Memory snapshot ===============\n");

    mem_list = mem_pool;
    while(NULL != mem_list)
    {
        STRU_MEM_BATCH * mem_batch = mem_list->first_batch;

        printf("mem_list %p slot_size %d batch_count %d free_slot_bitmap %p\n", 
                   mem_list, mem_list->slot_size, mem_list->batch_count, mem_list->free_slots_bitmap);
        bitmap_print_bitmap(mem_list->free_slots_bitmap, mem_list->bitmap_size);

        while (NULL != mem_batch)
        {
            printf("\t mem_batch %p batch_mem %p\n", mem_batch, mem_batch->batch_mem);
            mem_batch = mem_batch->next_batch;
        }

        mem_list = mem_list->next_list;
    }

    printf("==============================================\n");
}

void mem_mngr_init(void)
{
    // Here we are Allocating memory for the memory pool (mem_pool)
    mem_pool = (STRU_MEM_LIST *) malloc(sizeof(STRU_MEM_LIST));
    if (mem_pool == NULL) {
        // If allocation fails,  we print an error message and return
        fprintf(stderr, "Problem with Allocating the memory here\n");
        return;
    }

    // if it allocation is successful we  Initialize the memory pool's slot size, batch count, and next list pointer
    mem_pool->slot_size = MEM_ALIGNMENT_BOUNDARY;
    mem_pool->batch_count = 1;
    mem_pool->next_list = NULL;

    //  Here we are Calculating the size of the bitmap needed to track free slots
    size_t size_bitmap = (MEM_BATCH_SLOT_COUNT + 7) / 8;
    mem_pool->bitmap_size = size_bitmap;

    // After al Allocate memory for the free slots bitmap
    mem_pool->free_slots_bitmap = (unsigned char*) malloc(size_bitmap);
    if (mem_pool->free_slots_bitmap == NULL) {
        // If allocation fails, free the previously allocated memory and print an error message
        free(mem_pool);
        fprintf(stderr, "Problem with allocating memory for bitmap\n");
        return;
    }
    
    // else we initialize the bitmap with slots as 1 which means they are free
    memset(mem_pool->free_slots_bitmap, 0xFF, mem_pool->bitmap_size);

    // Now after allocation of memory for bitmap and initializing it we allocate memory for the first memory batch
    STRU_MEM_BATCH * batch = (STRU_MEM_BATCH *) malloc(sizeof(STRU_MEM_BATCH));
    if (batch == NULL) {
        // If allocation fails, we are freeing the previously allocated memory and print an error message
        free(mem_pool->free_slots_bitmap);
        free(mem_pool);
        fprintf(stderr, "There is problem  with allocating memory for mem_batch.\n");
        return;
    }

    // Initialize the memory batch's next batch pointer and allocate memory for the batch's memory
    batch->next_batch = NULL;
    // Allocate extra space for alignment
    size_t total_size = MEM_BATCH_SLOT_COUNT * mem_pool->slot_size + MEM_ALIGNMENT_BOUNDARY;
    batch->batch_mem = malloc(total_size);
    if (batch->batch_mem == NULL) {
        // If allocation fails, free the previously allocated memory and print an error message
        free(batch);
        free(mem_pool->free_slots_bitmap);
        free(mem_pool);
        fprintf(stderr, "Problem with  allocation of memory for batch_mem.\n");
        return;
    }

    // here we are Aligning the base address for proper memory alignment
    uintptr_t addr = (uintptr_t)batch->batch_mem;
    addr = (addr + MEM_ALIGNMENT_BOUNDARY - 1) & ~(MEM_ALIGNMENT_BOUNDARY - 1);
    batch->batch_mem = (void*)addr;

    // Set the first batch of the memory pool to the newly allocated batch
    mem_pool->first_batch = batch;
}

void mem_mngr_leave(void)
{
    STRU_MEM_LIST * list = mem_pool;
    
    while (list != NULL) {
        STRU_MEM_BATCH * batch = list->first_batch;
        
        while (batch != NULL) {
            STRU_MEM_BATCH * next_batch = batch->next_batch;
            free(batch->batch_mem);
            free(batch);
            batch = next_batch;
        }

        STRU_MEM_LIST * next_list = list->next_list;
        free(list->free_slots_bitmap);
        free(list);
        list = next_list;
    }
    
    mem_pool = NULL;
}

// Helper function to create a new memory  These is similiar to the mem_mngr_init function
static STRU_MEM_LIST * create(size_t slot_size) {
    // Allocate memory for the new list structure
    STRU_MEM_LIST * memory_list = (STRU_MEM_LIST *) malloc(sizeof(STRU_MEM_LIST));
    if (memory_list == NULL) {
        fprintf(stderr, "problem to allocate memory for memory_list.\n");
        return NULL;
    }

    // Initialize the memory list properties
    memory_list->slot_size = slot_size;
    memory_list->batch_count = 1;
    memory_list->next_list = NULL;

    // Calculate bitmap size and allocate memory for it
    size_t bitmap_size = (MEM_BATCH_SLOT_COUNT + 7) / 8;
    memory_list->bitmap_size = bitmap_size;
    memory_list->free_slots_bitmap = (unsigned char*) malloc(bitmap_size);
    if (memory_list->free_slots_bitmap == NULL) {
        free(memory_list);
        return NULL;
    }

    // Initialize bitmap with all slots marked as free
    memset(memory_list->free_slots_bitmap, 0xFF, bitmap_size);

    // Create the first batch
    STRU_MEM_BATCH * batch = (STRU_MEM_BATCH *) malloc(sizeof(STRU_MEM_BATCH));
    if (batch == NULL) {
        free(memory_list->free_slots_bitmap);
        free(memory_list);
        return NULL;
    }

    batch->next_batch = NULL;
    // Allocate extra space for alignment
    size_t total_size = MEM_BATCH_SLOT_COUNT * slot_size + MEM_ALIGNMENT_BOUNDARY;
    batch->batch_mem = malloc(total_size);
    if (batch->batch_mem == NULL) {
        free(batch);
        free(memory_list->free_slots_bitmap);
        free(memory_list);
        return NULL;
    }

    // Align the base address for proper memory alignment
    uintptr_t addr = (uintptr_t)batch->batch_mem;
    addr = (addr + MEM_ALIGNMENT_BOUNDARY - 1) & ~(MEM_ALIGNMENT_BOUNDARY - 1);
    batch->batch_mem = (void*)addr;

    memory_list->first_batch = batch;
    return memory_list;
}

// Helper function to expand memory list when current batch is full
static bool expanding_mem_list(STRU_MEM_LIST * memory_list) {
    // Create new batch structure
    STRU_MEM_BATCH * new_batch = (STRU_MEM_BATCH *) malloc(sizeof(STRU_MEM_BATCH));
    if (new_batch == NULL) {
        return false;
    }

    // Allocate extra space for alignment
    size_t total_size = MEM_BATCH_SLOT_COUNT * memory_list->slot_size + MEM_ALIGNMENT_BOUNDARY;
    new_batch->batch_mem = malloc(total_size);
    if (new_batch->batch_mem == NULL) {
        free(new_batch);
        return false;
    }

    // Align the base address
    uintptr_t addr = (uintptr_t)new_batch->batch_mem;
    addr = (addr + MEM_ALIGNMENT_BOUNDARY - 1) & ~(MEM_ALIGNMENT_BOUNDARY - 1);
    new_batch->batch_mem = (void*)addr;

    new_batch->next_batch = NULL;

    // Find the last batch and append new batch
    STRU_MEM_BATCH * last_batch = memory_list->first_batch;
    while (last_batch->next_batch != NULL) {
        last_batch = last_batch->next_batch;
    }
    last_batch->next_batch = new_batch;

    memory_list->batch_count++;

    // Update bitmap size for the new batch
    size_t new_bitmap_size = ((memory_list->batch_count * MEM_BATCH_SLOT_COUNT) + 7) / 8;
    unsigned char * new_bitmap = (unsigned char*) realloc(memory_list->free_slots_bitmap, new_bitmap_size);
    if (new_bitmap == NULL) {
        free(new_batch->batch_mem);
        free(new_batch);
        return false;
    }

    memory_list->free_slots_bitmap = new_bitmap;
    memset(memory_list->free_slots_bitmap + memory_list->bitmap_size, 0xFF, new_bitmap_size - memory_list->bitmap_size);
    memory_list->bitmap_size = new_bitmap_size;

    return true;
}

void * mem_mngr_alloc(size_t size) {
    // Check if the requested size is valid
    if (size > SLOT_ALLINED_SIZE(5 * MEM_ALIGNMENT_BOUNDARY) || size == 0) {
        return NULL;
    } 

    // Determine the slot size using SLOT_ALLINED_SIZE macro for proper alignment
    size_t slot_size = SLOT_ALLINED_SIZE(size);

    STRU_MEM_LIST * memory_list = mem_pool;
    STRU_MEM_LIST * prev_list = NULL;

    // Here we Search for a memory list with the matching slot size
    while (memory_list != NULL && memory_list->slot_size != slot_size) {
        prev_list = memory_list;
        memory_list = memory_list->next_list;
    }

    // If no matching memory list found, we are createing a new one
    if (memory_list == NULL) {
        memory_list = create(slot_size);
        if (memory_list == NULL) {
            return NULL;
        }

        if (prev_list != NULL) {
            prev_list->next_list = memory_list;
        } else {
            mem_pool = memory_list;
        }
    }

    // Find the first free slot in the memory list's bitmap
    int slot_index = bitmap_find_first_bit(memory_list->free_slots_bitmap, memory_list->bitmap_size, 1);
    if (slot_index == BITMAP_OP_NOT_FOUND) {
        // If no free slot is found, expand the memory list and find the first slot in the new batch
        if (!expanding_mem_list(memory_list)) {
            return NULL;
        }
        slot_index = (memory_list->batch_count - 1) * MEM_BATCH_SLOT_COUNT;
    }

    // Clear the bit in the bitmap to mark the slot as allocated
    bitmap_clear_bit(memory_list->free_slots_bitmap, memory_list->bitmap_size, slot_index);

    // Calculate the batch index and slot index within the batch
    size_t finding_batch_index = slot_index / MEM_BATCH_SLOT_COUNT;
    size_t finding_slot_in_batch = slot_index % MEM_BATCH_SLOT_COUNT;

    // Find the target batch
    STRU_MEM_BATCH * target = memory_list->first_batch;
    for (size_t i = 0; i < finding_batch_index; i++) {
        target = target->next_batch;
    }

    // Calculate aligned address and return the pointer to the allocated memory slot
    char* base_addr = (char*)target->batch_mem;
    uintptr_t aligned_addr = ((uintptr_t)base_addr + MEM_ALIGNMENT_BOUNDARY - 1) & ~(MEM_ALIGNMENT_BOUNDARY - 1);
    return (void*)(aligned_addr + finding_slot_in_batch * memory_list->slot_size);
}

void mem_mngr_free(void * ptr) {
    if (ptr == NULL) {
        return;
    }

    STRU_MEM_LIST * memory_list = mem_pool;
    bool found = false;

    while (memory_list != NULL && !found) {
        STRU_MEM_BATCH * batch = memory_list->first_batch;
        size_t batch_index = 0;

        while (batch != NULL && !found) {
            char * left_boundary = (char *)batch->batch_mem;
            char * right_boundary = left_boundary + (MEM_BATCH_SLOT_COUNT * memory_list->slot_size);

            if ((char *)ptr >= left_boundary && (char *)ptr < right_boundary) {
                ptrdiff_t offset = (char *)ptr - left_boundary;
                if (offset % memory_list->slot_size == 0) {
                    size_t slot_in_batch = offset / memory_list->slot_size;
                    size_t slot_index = (batch_index * MEM_BATCH_SLOT_COUNT) + slot_in_batch;

                    if (!bitmap_bit_is_set(memory_list->free_slots_bitmap, memory_list->bitmap_size, slot_index)) {
                        bitmap_set_bit(memory_list->free_slots_bitmap, memory_list->bitmap_size, slot_index);
                        found = true;
                    }
                }
            }
            batch = batch->next_batch;
            batch_index++;
        }
        memory_list = memory_list->next_list;
    }

    if (!found) {
        fprintf(stderr, "pointer not found in any batch\n");
    }
}