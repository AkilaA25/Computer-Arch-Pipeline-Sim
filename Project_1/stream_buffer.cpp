#include "cache.h"
#include "sim.h"
#include "stream_buffer.h"  // Include your new header
#include <algorithm>



bool Cache::check_hit_stream(uint32_t address, int& stream_index, int& buffer_index) {
    uint32_t block_add = (address >> bits_offset) << bits_offset;

    // Create array of valid stream buffers sorted by LRU (MRU first)
    vector<pair<uint32_t, int>> mru_sorted;  // pair of (lru_counter, stream_index)
    
    for (int i = 0; i < n; i++) {
        if (stream_set[i].valid) {
            mru_sorted.push_back(make_pair(stream_set[i].lru_counter, i));
        }
    }
    
    // Sort by lru_counter (ascending = MRU first, since lower counter = more recent)
    sort(mru_sorted.begin(), mru_sorted.end());
    
    // Check stream buffers in MRU order, return on first hit
    for (size_t idx = 0; idx < mru_sorted.size(); idx++) {
        int i = mru_sorted[idx].second;
        
        for (int j = 0; j < m; j++) {
            if (stream_set[i].buffer[j] == block_add) {
                stream_index = i;
                buffer_index = j;
                return true;  // Return immediately on first hit (MRU buffer)
            }
        }
    }

    return false;
}


void Cache::handle_stream_hit_miss(uint32_t address, uint32_t tag, uint32_t index, char op, int stream_index, int buffer_index) {
    // Find LRU way to replace in cache
    int lru_way = find_lru_way(index);
    
    // Check if we need to writeback
    if (cache[index].set[lru_way].valid && cache[index].set[lru_way].dirty) {
        uint32_t evict_address = cache[index].set[lru_way].address;
        evict_down(lru_way, index, evict_address);
    }

    // Allocate new block in cache (copy from stream buffer, no memory access)
    cache[index].set[lru_way].valid = true;
    cache[index].set[lru_way].dirty = (op == 'w');
    cache[index].set[lru_way].tag = tag;
    cache[index].set[lru_way].index = index;
    cache[index].set[lru_way].address = address;
    
    // Update LRU
    update_lru(lru_way, index);
    
    // Advance the stream buffer
    advance_stream_buffer(stream_index, buffer_index, address);
}



void Cache::advance_stream_buffer(int stream_index, int buffer_index, uint32_t address) {
    
    int remaining = m - buffer_index - 1;
    for (int i = 0; i < remaining; i++) {
        stream_set[stream_index].buffer[i] = stream_set[stream_index].buffer[buffer_index + 1 + i];
    }
    
    // Determine starting block for new prefetches
    uint32_t next_block;
    if (remaining > 0) {
        uint32_t last_block = stream_set[stream_index].buffer[remaining - 1];
        next_block = last_block + blocksize;
    } else {
        // Hit was on last block - need to generate all new blocks
        uint32_t block_address = (address >> bits_offset) << bits_offset;
        next_block = block_address + blocksize;
    }  
    
    // Fill new blocks at the end and prefetch them
    for (int i = remaining; i < m; i++) {
        stream_set[stream_index].buffer[i] = next_block;
        
        // Prefetch new blocks
        prefetch_count++;
        mem_traffic++;
        
        next_block += blocksize;
    }
    
    // Update stream buffer LRU
    update_stream_lru(stream_index);
}

void Cache::create_new_stream(uint32_t address) {
    uint32_t block_address = (address >> bits_offset) << bits_offset;
    
    // Find LRU stream buffer
    int lru_index = find_lru_stream_index();

    // Initialize new stream
    stream_set[lru_index].valid = true;
    
    // Fill with consecutive blocks starting from address + 1 block
    uint32_t next_block = block_address + blocksize;
    for (int i = 0; i < m; i++) {
        stream_set[lru_index].buffer[i] = next_block;

        prefetch_count++; // You'll need to add this counter
        mem_traffic++;
        next_block += blocksize;
    }
    
    // Update stream buffer LRU
    update_stream_lru(lru_index);
}

// Find LRU stream buffer
int Cache::find_lru_stream_index() {
    // First try to find an invalid stream buffer
    for (int i = 0; i < n; i++) {
        if (!stream_set[i].valid) {
            return i;
        }
    }
    
    // All valid, find LRU
    int lru_index = 0;
    uint32_t max_counter = stream_set[0].lru_counter;
    
    for (int i = 1; i < n; i++) {
        if (stream_set[i].lru_counter > max_counter) {
            max_counter = stream_set[i].lru_counter;
            lru_index = i;
        }
    }
    return lru_index;
}

// Update stream buffer LRU
void Cache::update_stream_lru(int stream_index) {
    uint32_t old_counter = stream_set[stream_index].lru_counter;
    stream_set[stream_index].lru_counter = 0;
    
    for (int i = 0; i < n; i++) {
        if (i != stream_index && stream_set[i].lru_counter <= old_counter) {
            stream_set[i].lru_counter++;
        }
    }
}

void Cache::print_measurements_L1() {
    printf("a. L1 reads:                   %u\n", reads);
    printf("b. L1 read misses:             %u\n", read_misses);
    printf("c. L1 writes:                  %u\n", writes);
    printf("d. L1 write misses:            %u\n", write_misses);
    printf("e. L1 miss rate:               %.4f\n", (float)(read_misses + write_misses) / (reads + writes));
    printf("f. L1 writebacks:              %u\n", writebacks);
    printf("g. L1 prefetches:              %u\n", prefetch_count);
}

void Cache::print_measurements_L2(int L1_writebacks) {
    printf("h. L2 reads (demand):          %u\n", demand_reads);
    printf("i. L2 read misses (demand):    %u\n", demand_read_misses);
    printf("j. L2 reads (prefetch):        %u\n", prefetch_reads);
    printf("k. L2 read misses (prefetch):  %u\n", prefetch_read_misses);
    printf("l. L2 writes:                  %u\n", L1_writebacks);
    printf("m. L2 write misses:            %u\n", write_misses);
    
    if (demand_reads > 0) {
        printf("n. L2 miss rate:               %.4f\n", (float)demand_read_misses / demand_reads);
    } else {
        printf("n. L2 miss rate:               0.0000\n");
    }
    
    printf("o. L2 writebacks:              %u\n", writebacks);
    printf("p. L2 prefetches:              %u\n", prefetch_count);
}