#include "sim_bp.h"

#pragma once
#include <vector>
#include <cstdint>
#include <iostream>
#include <iomanip>
#include <cmath>




class Bimodal {
    private:
        unsigned M2;
        std::vector<uint8_t> prediction_table;
        unsigned long predictions = 0;
        unsigned long mispredictions = 0;

    public:
        Bimodal(unsigned m2): 
            M2(m2), prediction_table(1 << m2, 2) {}     //constructor

        Bimodal() {}    //default

        bool predict(unsigned addr, unsigned &index){   //find 2:m+1 and find the counter there
            index = (addr >> 2) % (1 << M2);
            uint8_t counter = prediction_table[index];
            return (counter > 1);
        }

        void update(bool taken, unsigned index){
            if (taken){
                if (prediction_table[index] < 3)  // up till 3
                    prediction_table[index]++;
            } else{
                if (prediction_table[index] > 0)  // down till 0
                    prediction_table[index]--;
            }
        }

        void count_prediction(bool prediction, bool actual) {   //keep track of misses and hits
            predictions++;
            if (prediction != actual) {
                mispredictions++;
            }
        }
        
        void print_stats() {        //printing all info at the end
            printf("OUTPUT\n");
            printf(" number of predictions:    %lu\n", predictions);
            printf(" number of mispredictions: %lu\n", mispredictions);
            printf(" misprediction rate:       %.2f%%\n", 
                (100.0 * mispredictions) / predictions);
        }

        void print_table() const {
            printf("FINAL BIMODAL CONTENTS\n");
            for (unsigned i = 0; i < prediction_table.size(); i++)
                printf(" %u\t%u\n", i, prediction_table[i]);
        }

};


class GShare {
private:
        unsigned M1;
        unsigned N;
        unsigned GHR;                 
        std::vector<uint8_t> prediction_table;
        unsigned long predictions = 0;
        unsigned long mispredictions = 0;
public:
        
        GShare(unsigned m1, unsigned n):        //constructor
            M1(m1), N(n), GHR(0), prediction_table(1 << m1, 2) {}

        GShare() {}     //default

        bool predict(unsigned addr, unsigned &index){       //
            unsigned int M_bits = (addr >> 2) % (1 << M1);
            
            if (N == 0) {
                index = M_bits;
            } else {
                // get upper n bits and lower m-n bits
                unsigned int upper = (M_bits >> (M1 - N));
                unsigned int lower = M_bits % (1 << (M1 - N));
                
                // xor and append for the index
                unsigned int xor_result = upper ^ GHR;
                index = (xor_result << (M1 - N)) | lower;
            }
            
            uint8_t counter = prediction_table[index];
            return (counter > 1);
        }

        void update_counter(bool taken, unsigned index) {   // move up to 3 or down to 0 to count
            if (taken) {
                if (prediction_table[index] < 3)  
                    prediction_table[index]++;
            } else {
                if (prediction_table[index] > 0)  
                    prediction_table[index]--;
            }
        }

        void update_ghr(bool taken) {   //do ghr seperately for use in hybrid
            GHR = GHR >> 1;
            if (taken) {
                GHR |= (1 << (N - 1));
            }
        }
        
        void count_prediction(bool prediction, bool actual) {   //misprediction calcualtion
            predictions++;
            if (prediction != actual) {
                mispredictions++;
            }
        }
        
        void print_stats() {        //print all relevant values
            printf("OUTPUT\n");
            printf(" number of predictions:    %lu\n", predictions);
            printf(" number of mispredictions: %lu\n", mispredictions);
            printf(" misprediction rate:       %.2f%%\n", 
                (100.0 * mispredictions) / predictions);
        }

        void print_table() const {
            printf("FINAL GSHARE CONTENTS\n");
            for (unsigned i = 0; i < prediction_table.size(); i++)
                printf(" %u\t%u\n", i, prediction_table[i]);
        }    

};


class Hybrid {  // brother
    private:
        unsigned M1;
        unsigned M2;
        unsigned N;
        unsigned K;
        unsigned GHR;

        std::vector<uint8_t> chooser_table;
        unsigned long predictions = 0;
        unsigned long mispredictions = 0;

        friend class GShare;    //acces the other two classes
        friend class Bimodal;

    public:
        Hybrid(unsigned k, unsigned m1, unsigned n, unsigned m2):       //hybrid construcotr
            K(k), M1(m1), N(n), M2(m2), GHR(0), chooser_table(1 << k, 1) {}

        Hybrid() {}     //default

        bool predict(unsigned addr, unsigned &index){       //predict same as binomal
            index = (addr >> 2) % (1 << K);
            uint8_t counter = chooser_table[index];
            return (counter > 1);
        }

        void update(bool taken, unsigned index, bool b_is_correct, bool g_is_correct){  //up to 3 and down to 0 based t or f
            if (!b_is_correct && g_is_correct){
                if (chooser_table[index] < 3)  
                    chooser_table[index]++;
            }
            if (b_is_correct && !g_is_correct){
                if (chooser_table[index] > 0)  
                    chooser_table[index]--;
            }
        }

        void count_prediction(bool prediction, bool actual) {   //misclassificaiton calculation
            predictions++;
            if (prediction != actual) {
                mispredictions++;
            }
        }
        
        void print_stats() {        //show all final stats
            printf("OUTPUT\n");
            printf(" number of predictions:    %lu\n", predictions);
            printf(" number of mispredictions: %lu\n", mispredictions);
            printf(" misprediction rate:       %.2f%%\n", 
                (100.0 * mispredictions) / predictions);
        }

        void print_table() const {
            printf("FINAL CHOOSER CONTENTS\n");
            for (unsigned i = 0; i < chooser_table.size(); i++)
                printf(" %u\t%u\n", i, chooser_table[i]);
        }

};


void BimodalPredict(Bimodal &b, unsigned long addr, char outcome);
void GsharePredict(GShare &b, unsigned long addr, char outcome);
void HybridPredict(Hybrid &h, Bimodal &b_h, GShare &g_h, unsigned long addr, char outcome);
