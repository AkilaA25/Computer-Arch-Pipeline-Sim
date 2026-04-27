#ifndef STREAM_BUFFER_H
#define STREAM_BUFFER_H

#include <vector>
#include <cstdint>
using std::vector;


struct stream_buffer{
    bool valid = 0;
    uint32_t lru_counter = 0;
    vector<uint32_t> buffer;
};


#endif // STREAM_BUFFER_H
