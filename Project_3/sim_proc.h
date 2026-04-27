#ifndef SIM_PROC_H
#define SIM_PROC_H

typedef struct proc_params{
    unsigned long int rob_size;
    unsigned long int iq_size;
    unsigned long int width;
}proc_params;

// Put additional data structures here as per your requirement

// Initialize the processor simulator
void setup_proc(proc_params params, FILE* trace_fp);

// Pipeline stage functions (called in reverse order)
void Retire();
void Writeback();
void Execute();
void Issue();
void Dispatch();
void RegRead();
void Rename();
void Decode();
void Fetch();

// Advance cycle and check if simulation should continue
bool Advance_Cycle();

// Print final statistics
void print_stats(const char* trace_file);

#endif
