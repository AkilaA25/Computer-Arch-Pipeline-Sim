#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <vector>
#include <algorithm>
#include "sim_proc.h"

// trace that tracks pretty much everything for an instruction
typedef struct instr_trace_t {
    int seq_no;
    int op_type;
    int src1, src2, dst;
    
    // timing info
    int FE_cycle, FE_dur;
    int DE_cycle, DE_dur;
    int RN_cycle, RN_dur;
    int RR_cycle, RR_dur;
    int DI_cycle, DI_dur;
    int IS_cycle, IS_dur;
    int EX_cycle, EX_dur;
    int WB_cycle, WB_dur;
    int RT_cycle, RT_dur;
    int actual_retire_cycle;
    
    uint64_t pc;
    
    // readiness info
    int dst_tag;        // the rob tag assigned to dst
    int src1_tag;        // rob tag for src1  - disable with -1
    int src2_tag;        // rob tag for src2 
    bool src1_ready;    
    bool src2_ready;     

    int src1_seq;        // sequence number for check in ready
    int src2_seq;        
    
} instr_trace_t;

// rename map table
typedef struct {
    bool valid;
    int rob_tag;
} RMTEntry;

// rob
typedef struct {
    bool busy;
    int seq_no;
    int op_type;
    int dst;
    bool ready;
    instr_trace_t *trace;
} ROBEntry;

// iq
typedef struct {
    bool busy;
    int seq_no;
    int op_type;
    int dst_tag;
    int src1_tag;
    int src2_tag;
    bool src1_ready;
    bool src2_ready;
    instr_trace_t *trace;
} IQEntry;

// execute list
typedef struct {
    bool busy;
    int remaining;
    instr_trace_t *trace;
    int rob_idx;
} EXEntry;

// global variables
static proc_params proc_p;
static FILE *trace_fp;
static int current_cycle = 0;
static int next_seq_no = 0;
static bool trace_depleted = false;

// data structures
static RMTEntry *RMT;
static ROBEntry *ROB;
static IQEntry *IQ;
static EXEntry *execute_list;

static int ROB_head = 0;
static int ROB_tail = 0;
static int ROB_count = 0;

// pipeline register bundles that are going to move up each cycle
static std::vector<instr_trace_t*> DE;
static std::vector<instr_trace_t*> RN;
static std::vector<instr_trace_t*> RR;
static std::vector<instr_trace_t*> DI;
static std::vector<instr_trace_t*> WB;

// for the last thing outting stats
static std::vector<instr_trace_t*> all_instructions;
static int total_instructions = 0;

// helps code look clean
static int get_latency(int op_type) {
    switch(op_type) {
        case 0: return 1;
        case 1: return 2;
        case 2: return 5;
        default: return 1;
    }
}

void setup_proc(proc_params params, FILE* fp) { //setup code
    proc_p = params;
    trace_fp = fp;
    current_cycle = 0;
    next_seq_no = 0;
    trace_depleted = false;
    
    // rmt space making
    RMT = new RMTEntry[67];
    for (int i = 0; i < 67; i++) {
        RMT[i].valid = false;
        RMT[i].rob_tag = -1;
    }
    
    //  rob space
    ROB = new ROBEntry[params.rob_size];
    for (unsigned i = 0; i < params.rob_size; i++) {
        ROB[i].busy = false;
        ROB[i].ready = false;
        ROB[i].trace = NULL;
    }
    ROB_head = 0;
    ROB_tail = 0;
    ROB_count = 0;
    
    //  iq space
    IQ = new IQEntry[params.iq_size];
    for (unsigned i = 0; i < params.iq_size; i++) {
        IQ[i].busy = false;
    }
    
    // width times 5 space
    int ex_size = params.width * 5;
    execute_list = new EXEntry[ex_size];
    for (int i = 0; i < ex_size; i++) {
        execute_list[i].busy = false;
    }
    
    // clear everything
    DE.clear();
    RN.clear();
    RR.clear();
    DI.clear();
    WB.clear();
    
    all_instructions.clear();
    total_instructions = 0;
}

void Retire() {
    unsigned retired_this_cycle = 0;
    
    while (retired_this_cycle < proc_p.width && ROB_count > 0) {
        ROBEntry *entry = &ROB[ROB_head];

        if (!entry->busy) { //checks if allowed to retire
            break;
        }
        
        if (!entry->ready) {
            break;
        }
        
        entry->trace->RT_cycle = current_cycle;
        entry->trace->actual_retire_cycle = current_cycle;
        
        // clear rmt mapping if this rob entry is the current mapping
        if (entry->dst != -1) {
            if (RMT[entry->dst].valid && RMT[entry->dst].rob_tag == ROB_head) {
                RMT[entry->dst].valid = false;
            }
        }
        
        // clear stuff
        entry->busy = false;
        entry->ready = false;
        entry->trace = NULL;
        
        // move head
        ROB_head = (ROB_head + 1) % proc_p.rob_size;
        ROB_count--;
        retired_this_cycle++;
    }
}

void Writeback() {

    for (size_t i = 0; i < WB.size(); i++) {
        instr_trace_t *trace = WB[i];
        
        trace->WB_cycle = current_cycle;
        
        int rob_idx = trace->dst_tag;
        
        if (rob_idx != -1) {    // checks for ARF
            ROB[rob_idx].ready = true;
            ROB[rob_idx].trace = trace;
        }
    }
    
    WB.clear();
}

void Execute() {
    int ex_size = proc_p.width * 5;
    std::vector<int> finished_indices;
    

    for (int i = 0; i < ex_size; i++) { //stuff finishing now
        if (execute_list[i].busy) {
            execute_list[i].remaining--;
            
            if (execute_list[i].remaining == 0) {
                finished_indices.push_back(i);
            }
        }
    }
    
    for (size_t i = 0; i < finished_indices.size(); i++) {
        int idx = finished_indices[i];
        instr_trace_t *trace = execute_list[idx].trace;
        int rob_idx = execute_list[idx].rob_idx;

        trace->EX_cycle = current_cycle;
        
        WB.push_back(trace); // move finishign stuff to writeback
        
        
        // wake up in iq
        for (unsigned j = 0; j < proc_p.iq_size; j++) {
            if (IQ[j].busy) {
                if (IQ[j].src1_tag == rob_idx && !IQ[j].src1_ready) {
                    IQ[j].src1_ready = true;
                }
                if (IQ[j].src2_tag == rob_idx && !IQ[j].src2_ready) {
                    IQ[j].src2_ready = true;
                }
            }
        }
        
        // wake up in di - dis not working idk uhh
        for (size_t j = 0; j < DI.size(); j++) {
            instr_trace_t *di_trace = DI[j];
            
            if (di_trace->src1_tag == rob_idx && !di_trace->src1_ready) {
                di_trace->src1_ready = true;
            }
            if (di_trace->src2_tag == rob_idx && !di_trace->src2_ready) {
                di_trace->src2_ready = true;
            }
        }
        
        // wake up in rr thing
        for (size_t j = 0; j < RR.size(); j++) {
            instr_trace_t *rr_trace = RR[j];
            
            if (rr_trace->src1_tag == rob_idx && !rr_trace->src1_ready) {
                rr_trace->src1_ready = true;
            }
            if (rr_trace->src2_tag == rob_idx && !rr_trace->src2_ready) {
                rr_trace->src2_ready = true;
            }
        }
        
        // clean
        execute_list[idx].busy = false;
    }
}

void Issue() {
    
    std::vector<int> candidates;
    
    for (unsigned i = 0; i < proc_p.iq_size; i++) { //finding ready ones
        if (IQ[i].busy && IQ[i].src1_ready && IQ[i].src2_ready) {
            candidates.push_back(i);
        }
    }
    
    // sort in order
    std::sort(candidates.begin(), candidates.end(), [](int a, int b) {
        return IQ[a].seq_no < IQ[b].seq_no;
    });
    
    unsigned issued = 0;
    int ex_size = proc_p.width * 5;
    
    for (size_t i = 0; i < candidates.size() && issued < proc_p.width; i++) {   //only issue < width
        int iq_idx = candidates[i];
        
        // free spots
        int ex_slot = -1;
        for (int j = 0; j < ex_size; j++) {
            if (!execute_list[j].busy) {
                ex_slot = j;
                break;
            }
        }
        
        if (ex_slot == -1) {
            break;
        }
        
        IQEntry *iq_entry = &IQ[iq_idx];
        
        iq_entry->trace->IS_cycle = current_cycle;
        
        // execute it
        execute_list[ex_slot].busy = true;
        execute_list[ex_slot].remaining = get_latency(iq_entry->op_type);
        execute_list[ex_slot].trace = iq_entry->trace;
        execute_list[ex_slot].rob_idx = iq_entry->dst_tag;
        
        iq_entry->busy = false;
        issued++;
    }
}

void Dispatch() {
    if (DI.empty()) {
        return;
    }
    
    // free iq
    unsigned free_iq = 0;
    for (unsigned i = 0; i < proc_p.iq_size; i++) {
        if (!IQ[i].busy) {
            free_iq++;
        }
    }
    
    if (free_iq < DI.size()) {
        return;
    }
    
    // if enough spcae send
    for (size_t i = 0; i < DI.size(); i++) {
        instr_trace_t *trace = DI[i];
        
        trace->DI_cycle = current_cycle;
        
        int iq_idx = -1;
        for (unsigned j = 0; j < proc_p.iq_size; j++) {
            if (!IQ[j].busy) {
                iq_idx = j;
                break;
            }
        }
        
        if (iq_idx == -1) {
            continue;
        }
        
        //fill entry
        IQEntry *iq_entry = &IQ[iq_idx];
        iq_entry->busy = true;
        iq_entry->seq_no = trace->seq_no;
        iq_entry->op_type = trace->op_type;
        iq_entry->trace = trace;
        iq_entry->dst_tag = trace->dst_tag;
        iq_entry->src1_tag = trace->src1_tag;
        iq_entry->src1_ready = trace->src1_ready;
        iq_entry->src2_tag = trace->src2_tag;
        iq_entry->src2_ready = trace->src2_ready;
    }
    
    DI.clear();
}

void RegRead() {
    if (RR.empty()) {   //checks
        return;
    }
    
    if (!DI.empty()) {
        return;
    }
    
    // assigns the ready only
    for (size_t i = 0; i < RR.size(); i++) {
        instr_trace_t *trace = RR[i];
        
        trace->RR_cycle = current_cycle;
        
        if (!trace->src1_ready) {       //so it doesnt get replaced by the ROB
            if (trace->src1_tag == -1) {
                trace->src1_ready = true;
            } else if (!ROB[trace->src1_tag].busy) {
                // producer retired
                trace->src1_ready = true;
            } else if (ROB[trace->src1_tag].seq_no != trace->src1_seq) {
                // rob entry reused
                trace->src1_ready = true;
            } else {
                // normal check if ready
                trace->src1_ready = ROB[trace->src1_tag].ready;
            }
        }
        
        if (!trace->src2_ready) {
            if (trace->src2_tag == -1) {
                trace->src2_ready = true;
            } else if (!ROB[trace->src2_tag].busy) {
                // producer has retired
                trace->src2_ready = true;
            } else if (ROB[trace->src2_tag].seq_no != trace->src2_seq) {
                // rob entry reused
                trace->src2_ready = true;
            } else {
                // still in rob
                trace->src2_ready = ROB[trace->src2_tag].ready;
            }
        }
    }
    
    // move rr
    DI = RR;
    RR.clear();
}

void Rename() {
    if (RN.empty()) {
        return;
    }
    
    if (!RR.empty()) {
        return;
    }
    
    if ((int)RN.size() > (int)proc_p.rob_size - ROB_count) {
        return;
    }
    
    for (size_t i = 0; i < RN.size(); i++) {
        instr_trace_t *trace = RN[i];
        
        trace->RN_cycle = current_cycle;
        
        // rob space
        int rob_idx = ROB_tail;
        ROB[rob_idx].busy = true;
        ROB[rob_idx].seq_no = trace->seq_no;
        ROB[rob_idx].op_type = trace->op_type;
        ROB[rob_idx].dst = trace->dst;
        ROB[rob_idx].ready = false;
        ROB[rob_idx].trace = trace;
        
        // rename
        if (trace->src1 == -1) {    //arf
            trace->src1_tag = -1;
            trace->src1_seq = -1;
        } else {
            if (RMT[trace->src1].valid) {   //renamed
                trace->src1_tag = RMT[trace->src1].rob_tag;
                trace->src1_seq = ROB[trace->src1_tag].seq_no;
            } else {
                trace->src1_tag = -1;
                trace->src1_seq = -1;
            }
        }
        
        if (trace->src2 == -1) {
            trace->src2_tag = -1;
            trace->src2_seq = -1;
        } else {
            if (RMT[trace->src2].valid) {
                trace->src2_tag = RMT[trace->src2].rob_tag;
                trace->src2_seq = ROB[trace->src2_tag].seq_no;
            } else {
                trace->src2_tag = -1;
                trace->src2_seq = -1;
            }
        }
        
        // always set dst_tag
        trace->dst_tag = rob_idx;
        
        // update rmt only if destination is there
        if (trace->dst != -1) {
            RMT[trace->dst].valid = true;
            RMT[trace->dst].rob_tag = rob_idx;
        }
        
        ROB_tail = (ROB_tail + 1) % proc_p.rob_size;
        ROB_count++;
    }
    
    // move
    RR = RN;
    RN.clear();
}

void Decode() {
    if (DE.empty()) {      //stuff check idk
        return;
    }
    
    if (!RN.empty()) {
        return;
    }
    
    // do nothing p much
    for (size_t i = 0; i < DE.size(); i++) {
        instr_trace_t *trace = DE[i];
        trace->DE_cycle = current_cycle;
    }
    
    // move de to rn
    RN = DE;
    DE.clear();
}

void Fetch() {
    if (trace_depleted) {
        return;
    }
    
    if (!DE.empty()) {
        return;
    }
    
    // fetch = width size
    for (unsigned i = 0; i < proc_p.width; i++) {
        uint64_t pc;
        int op_type, dst, src1, src2;
        
        if (fscanf(trace_fp, "%lx %d %d %d %d", &pc, &op_type, &dst, &src1, &src2) == EOF) {
            trace_depleted = true;
            break;
        }
        
        // make trace and initialize with stuff
        instr_trace_t *trace = new instr_trace_t();
        trace->seq_no = next_seq_no++;
        trace->op_type = op_type;
        trace->src1 = src1;
        trace->src2 = src2;
        trace->dst = dst;
        trace->pc = pc;
        
        // timing
        trace->FE_cycle = current_cycle;
        
        //tag and ready
        trace->dst_tag = -1;
        trace->src1_tag = -1;
        trace->src2_tag = -1;
        trace->src1_ready = false;
        trace->src2_ready = false;
        trace->src1_seq = -1;  
        trace->src2_seq = -1; 
        
        // more timing
        trace->DE_cycle = trace->RN_cycle = trace->RR_cycle = -1;
        trace->DI_cycle = trace->IS_cycle = trace->EX_cycle = -1;
        trace->WB_cycle = trace->RT_cycle = -1;
        trace->DE_dur = trace->RN_dur = trace->RR_dur = 1;
        trace->DI_dur = trace->IS_dur = trace->EX_dur = 1;
        trace->WB_dur = trace->RT_dur = 1;
        trace->actual_retire_cycle = -1;
        
        DE.push_back(trace);
        all_instructions.push_back(trace);
        total_instructions++;
    }
}

bool Advance_Cycle() {
    current_cycle++;
    
    // check continue and if thre isnt more instructions
    if (trace_depleted && ROB_count == 0 && DE.empty() && RN.empty() && RR.empty() && DI.empty()) { //make sur everythin is emoty
        bool ex_empty = true;
        int ex_size = proc_p.width * 5;
        for (int i = 0; i < ex_size; i++) {
            if (execute_list[i].busy) {
                ex_empty = false;
                break;
            }
        }
        
        if (ex_empty) {
            return false;
        }
    }
    
    return true;
}

void print_stats(const char* trace_file) {
    // all timing stuff
    for (int i = 0; i < total_instructions; i++) {  //the basis is that cycle marks the end not the start
        instr_trace_t *r = all_instructions[i];
        
        int FE_begin = r->FE_cycle;  // fe_cycle is the start
        int DE_begin = r->FE_cycle + 1;  // just add 1 to the previous cycles end
        int RN_begin = r->DE_cycle + 1;  
        int RR_begin = r->RN_cycle + 1;
        int DI_begin = r->RR_cycle + 1;
        int IS_begin = r->DI_cycle + 1;
        int EX_begin = r->IS_cycle + 1;
        int WB_begin = r->EX_cycle + 1;
        int RT_begin = r->WB_cycle + 1;
        
        // substract from the end to get dur
        r->FE_dur = DE_begin - FE_begin;
        r->DE_dur = RN_begin - DE_begin;
        r->RN_dur = RR_begin - RN_begin;
        r->RR_dur = DI_begin - RR_begin;
        r->DI_dur = IS_begin - DI_begin;
        r->IS_dur = EX_begin - IS_begin;
        r->EX_dur = WB_begin - EX_begin;
        r->WB_dur = RT_begin - WB_begin;
        r->RT_dur = r->actual_retire_cycle - RT_begin + 1;
        
        printf("%d fu{%d} src{%d,%d} dst{%d} FE{%d,%d} DE{%d,%d} RN{%d,%d} RR{%d,%d} DI{%d,%d} IS{%d,%d} EX{%d,%d} WB{%d,%d} RT{%d,%d}\n",
               r->seq_no, r->op_type, r->src1, r->src2, r->dst,
               FE_begin, r->FE_dur,
               DE_begin, r->DE_dur,
               RN_begin, r->RN_dur,
               RR_begin, r->RR_dur,
               DI_begin, r->DI_dur,     //big ahh print
               IS_begin, r->IS_dur,
               EX_begin, r->EX_dur,
               WB_begin, r->WB_dur,
               RT_begin, r->RT_dur);
    }
    
    // summary
    printf("# === Simulator Command =========\n");
    printf("# ./sim %lu %lu %lu %s\n", proc_p.rob_size, proc_p.iq_size, proc_p.width, trace_file);
    printf("# === Processor Configuration ===\n");
    printf("# ROB_SIZE = %lu\n", proc_p.rob_size);
    printf("# IQ_SIZE  = %lu\n", proc_p.iq_size);
    printf("# WIDTH    = %lu\n", proc_p.width);
    printf("# === Simulation Results ========\n");
    printf("# Dynamic Instruction Count    = %d\n", total_instructions);
    printf("# Cycles                       = %d\n", current_cycle);
    printf("# Instructions Per Cycle (IPC) = %.2f\n", 
           (float)total_instructions / (float)current_cycle);
    
    // clean not neede but nice 
    for (int i = 0; i < total_instructions; i++) {
        delete all_instructions[i];
    }
    delete[] RMT;
    delete[] ROB;
    delete[] IQ;
    delete[] execute_list;
}