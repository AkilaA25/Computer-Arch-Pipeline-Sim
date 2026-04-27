#include "cache.h"
#include "sim.h"
#include "stream_buffer.h"  // Include your new header
#include <algorithm>
#include <cmath>

Cache::Cache(uint32_t size, uint32_t blocksize, uint32_t assoc, uint32_t n, uint32_t m){

    this->size = size;
    this->blocksize = blocksize;
    this->assoc = assoc;
    this->sets = size / (blocksize * assoc);

    //number of bits per thing
    this->bits_offset = log2(blocksize);
    this->bits_index = log2(sets);

    reads = writes = 0;
    read_misses = write_misses = 0;
    writebacks = 0;
    mem_traffic = 0;
    prefetch_count = 0;
    demand_reads = 0;
    prefetch_reads = 0;
    demand_read_misses = 0;
    prefetch_read_misses = 0;

    cache.resize(this->sets);
    for (uint32_t i = 0; i < this->sets; i++) {
        cache[i].set.resize(this->assoc);  // allocate blocks in each set
    }

    //prefetching
    this->n = n;
    this->m = m;
    if (n > 0) {
        stream_set.resize(n);
        for (uint32_t i = 0; i < n; i++) {
            stream_set[i].buffer.resize(m);
        }
    }

    next_cache = nullptr;

}


bool Cache::handle_request(char op, uint32_t address){
    uint32_t tag, index;
    parse_address(address, tag, index);  
    int way, stream_index, buffer_index = -1;

    bool cache_hit = check_hit_cache(tag, index, way);
    bool stream_hit = check_hit_stream(address, stream_index, buffer_index);

    if (op == 'r'){
        reads++;

        if (next_cache == nullptr) {
            demand_reads++;
        }

        if(cache_hit){
            update_lru(way, index);
            if (stream_hit){
                advance_stream_buffer(stream_index, buffer_index, address);
            }
            return true;            
        } else {
            if (stream_hit){
                handle_stream_hit_miss(address, tag, index, op, stream_index, buffer_index);
            }
            else{
                read_misses++;

                demand_read_misses++;
                
                handle_miss(address, tag, index, op);
                if (n > 0) {    //if has a stream
                    create_new_stream(address);
                }
            }

        }
    } else if (op == 'w'){
        writes++;
        
        if (cache_hit) {
            // Scenario #3 or #4: Cache hit
            cache[index].set[way].dirty = true;
            update_lru(way, index);
            if (stream_hit) {
                // Scenario #4: Hit in both cache and stream buffer
                advance_stream_buffer(stream_index, buffer_index, address);
            }
            return true;
        } else {
            // Cache miss
            if (stream_hit) {
                // Scenario #2: Miss in cache, hit in stream buffer
                handle_stream_hit_miss(address, tag, index, op, stream_index, buffer_index);
            } else {
                // Scenario #1: Miss in both cache and stream buffer
                write_misses++;
                handle_miss(address, tag, index, op);
                if (n > 0) {
                    create_new_stream(address);
                }
            }
            return true;
        }
    }
    return false;
}


void Cache::printConfig(const std::string& name) {
    printf("===== %s Cache =====\n", name.c_str());
    printf("Address: %p\n", this);
    printf("Sets: %u\n", this->sets);
    printf("Associativity: %u\n", this->assoc);
    printf("Cache Size (bytes): %u\n", this->size);
    printf("\n");
}


void Cache::print_cache(uint32_t index) {
    printf("set %6u:", index);
    
    // Create array of valid blocks sorted by LRU
    vector<pair<uint32_t, size_t>> lru_sorted;  // pair of (lru_counter, way)
    
    for (size_t i = 0; i < cache[index].set.size(); i++) {
        if (cache[index].set[i].valid) {
            lru_sorted.push_back(make_pair(cache[index].set[i].lru_counter, i));
        }
    }
    
    // Sort by lru_counter (ascending = MRU first)
    sort(lru_sorted.begin(), lru_sorted.end());
    
    // Print in LRU order
    for (size_t idx = 0; idx < lru_sorted.size(); idx++) {
        size_t i = lru_sorted[idx].second;
        printf("   %7x", cache[index].set[i].tag);
        if (cache[index].set[i].dirty) {
            printf(" D");
        } else {
            printf("  ");
        }
    }
    printf("\n");
}

void Cache::print_stream_buffers() {
    printf("===== Stream Buffer(s) contents =====\n");
    
    // Create array of stream buffer indices sorted by LRU (MRU first)
    vector<pair<uint32_t, int>> lru_sorted;  // pair of (lru_counter, index)
    
    for (int i = 0; i < n; i++) {
        if (stream_set[i].valid) {
            lru_sorted.push_back(make_pair(stream_set[i].lru_counter, i));
        }
    }
    
    // Sort by lru_counter (ascending = MRU first since lower counter = more recent)
    sort(lru_sorted.begin(), lru_sorted.end());
    
    // Print in LRU order
    for (size_t idx = 0; idx < lru_sorted.size(); idx++) {
        int i = lru_sorted[idx].second;
        printf(" ");
        for (int j = 0; j < m; j++) {
            uint32_t block_addr = stream_set[i].buffer[j] >> bits_offset;
            printf("%8x", block_addr);
            if (j < m - 1) printf(" ");
        }
        printf("\n");
    }
}



bool Cache::handle_miss(uint32_t address, uint32_t tag, uint32_t index, char op){
    // Find LRU way to replace
    int lru_way = find_lru_way(index);
    
    // Check if we need to writeback
    if (cache[index].set[lru_way].valid && cache[index].set[lru_way].dirty) {
        uint32_t evict_address = cache[index].set[lru_way].address;
        evict_down(lru_way, index, evict_address);
    }

    // Allocate new block
    cache[index].set[lru_way].valid = true;
    cache[index].set[lru_way].dirty = (op == 'w');  // Set dirty if write miss
    cache[index].set[lru_way].tag = tag;
    cache[index].set[lru_way].index = index;
    cache[index].set[lru_way].address = address;

    
    // Update LRU
    update_lru(lru_way, index);
    
    // Fetch from next level or memory
    if (next_cache != nullptr) {
        next_cache->handle_request('r', address);
    }
    else{
        mem_traffic++;
    }
    // If no next level cache, fetch from main memory (implicit)
    
    return true;
}

void Cache::evict_down(int way, uint32_t index, uint32_t address) {
    writebacks++;
    
    if (next_cache != nullptr) {        
        next_cache->handle_request('w', address);
    } else {
        mem_traffic++;  // Add this line
    }
    // If no next level cache, writeback goes to main memory (implicit)
    
    // Mark block as clean after writeback
    cache[index].set[way].dirty = false;
}

void Cache::update_lru(int way, uint32_t index){
    uint32_t old_counter = cache[index].set[way].lru_counter;
    
    // Move accessed block to MRU position (counter 0)
    cache[index].set[way].lru_counter = 0;
    
    // Increment counters for all blocks that were more recently used
    for (uint32_t i = 0; i < cache[index].set.size(); i++) {
        if (i != way && cache[index].set[i].lru_counter <= old_counter) {
            cache[index].set[i].lru_counter++;
        }
    }
}

int Cache::find_lru_way(uint32_t index) {
    // First, try to find an invalid (empty) block
    for (uint32_t i = 0; i < cache[index].set.size(); i++) {
        if (!cache[index].set[i].valid) {
            return i;
        }
    }
    
    // If all blocks are valid, find the LRU block
    int lru_way = 0;
    uint32_t max_counter = cache[index].set[0].lru_counter;
    
    for (uint32_t i = 1; i < cache[index].set.size(); i++) {
        if (cache[index].set[i].lru_counter > max_counter) {
            max_counter = cache[index].set[i].lru_counter;
            lru_way = i;
        }
    }
    return lru_way;
}

void Cache::parse_address(uint32_t address, uint32_t& tag, uint32_t& index){
    uint32_t addr_no_offset = address >> bits_offset;
    index = addr_no_offset % sets;
    tag = addr_no_offset >> bits_index;
}

// Helper function to check if address hits in cache
bool Cache::check_hit_cache(uint32_t tag, uint32_t index, int& way) {
    
    for (int i = 0; i < cache[index].set.size(); i++) {        
        if (cache[index].set[i].valid && cache[index].set[i].tag == tag) {
            way = i;
            return true;
        }
    }
    return false;
}