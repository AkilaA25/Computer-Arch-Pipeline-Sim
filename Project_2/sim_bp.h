#ifndef SIM_BP_H
#define SIM_BP_H

//How to run it on x64 Native:
//cd "C:\Users\akila\Documents\ECE_563\Project_2"
//cl /O2 /EHsc sim_bp.cc branch_predictor.cpp /Fe:sim.exe
//sim bimodal 12 gcc_trace.txt

typedef struct bp_params{
    unsigned long int K;
    unsigned long int M1;
    unsigned long int M2;
    unsigned long int N;
    char*             bp_name;
}bp_params;

// Put additional data structures here as per your requirement

#endif
