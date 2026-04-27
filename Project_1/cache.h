#include <vector>
#include <cstdint>
#include <stdio.h>
#include <inttypes.h>
#include <iostream>
#include "sim.h"
#include "stream_buffer.h"  // Include your new header
using namespace std;


struct cache_block{
    bool dirty = 0;
    bool valid = 0;
    uint32_t tag = 0;
    uint32_t index = 0;
    uint32_t address = 0;
    uint32_t lru_counter = 0;
};

struct cache_set {
    vector<cache_block> set;
    //add more to this later
};

class Cache{
    private:
        vector<cache_set> cache;

        uint32_t size;
        uint32_t blocksize;
        uint32_t assoc;
        uint32_t sets;
            
        //number of bits per thing
        uint32_t bits_offset;
        uint32_t bits_index;

        int reads, writes;
        int read_misses, write_misses;
        int writebacks;
        int mem_traffic;
        int prefetch_count;
        int demand_reads;
        int prefetch_reads;
        int demand_read_misses;
        int prefetch_read_misses;
            
        //steam buffers
        uint32_t n;
        uint32_t m;
        vector<stream_buffer> stream_set;

        Cache* next_cache;

    public:
        Cache(uint32_t size, uint32_t blocksize, uint32_t assoc, uint32_t n, uint32_t m);
            
        void print_cache(uint32_t index);
        void print_stream_buffers();
        void parse_address(uint32_t address, uint32_t& tag, uint32_t& index);
        void set_next_cache(Cache* cache) {next_cache = cache;}
        uint32_t get_sets() {return sets;}
        bool check_hit_cache(uint32_t tag, uint32_t index, int& way);
        bool handle_request(char op, uint32_t address);
        void update_lru(int way, uint32_t index);
        int find_lru_way(uint32_t index);
        void evict_down(int way, uint32_t index, uint32_t address);
        bool handle_miss(uint32_t address, uint32_t tag, uint32_t index, char op);
        
        int get_memory_traffic(){return mem_traffic;}
        int get_writebacks(){return writebacks;}
        int get_reads(){return reads;}
        int get_writes(){return writes;}
        int get_read_misses(){return read_misses;}
        int get_write_misses(){return write_misses;}
        int get_prefetch_count(){return prefetch_count;}
        uint32_t get_n(){return n;}
        int get_demand_reads() {return demand_reads;}
        int get_prefetch_reads() {return prefetch_reads;}
        int get_demand_read_misses() {return demand_read_misses;}
        int get_prefetch_read_misses() {return prefetch_read_misses;}

        void print_measurements_L1();
        void print_measurements_L2(int L1_writebacks);

        //stream buffer
        bool check_hit_stream(uint32_t address, int& stream_index, int& buffer_index);
        void handle_stream_hit_miss(uint32_t address, uint32_t tag, uint32_t index, char op, int stream_index, int buffer_index);
        void advance_stream_buffer(int stream_index, int buffer_index, uint32_t address);
        void create_new_stream(uint32_t address);
        int find_lru_stream_index();
        void update_stream_lru(int stream_index);

        

        void printConfig(const std::string& name);
};