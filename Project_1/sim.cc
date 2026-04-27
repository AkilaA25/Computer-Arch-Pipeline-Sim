#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>
#include <iostream>
#include <cmath>
using namespace std;
#include "sim.h"
#include "cache.h"


/*  "argc" holds the number of command-line arguments.
    "argv[]" holds the arguments themselves.

    Example:
    ./sim 32 8192 4 262144 8 3 10 gcc_trace.txt
    argc = 9
    argv[0] = "./sim"
    argv[1] = "32"
    argv[2] = "8192"
    ... and so on
*/
int main (int argc, char *argv[]) {
   FILE *fp;			// File pointer.
   char *trace_file;		// This variable holds the trace file name.
   cache_params_t params;	// Look at the sim.h header file for the definition of struct cache_params_t.
   char rw;			// This variable holds the request's type (read or write) obtained from the trace.
   uint32_t addr;		// This variable holds the request's address obtained from the trace.
				// The header file <inttypes.h> above defines signed and unsigned integers of various sizes in a machine-agnostic way.  "uint32_t" is an unsigned integer of 32 bits.

   // Exit with an error if the number of command-line arguments is incorrect.
   if (argc != 9) {
      printf("Error: Expected 8 command-line arguments but was provided %d.\n", (argc - 1));
      exit(EXIT_FAILURE);
   }
    
   // "atoi()" (included by <stdlib.h>) converts a string (char *) to an integer (int).
   params.BLOCKSIZE = (uint32_t) atoi(argv[1]);
   params.L1_SIZE   = (uint32_t) atoi(argv[2]);
   params.L1_ASSOC  = (uint32_t) atoi(argv[3]);
   params.L2_SIZE   = (uint32_t) atoi(argv[4]);
   params.L2_ASSOC  = (uint32_t) atoi(argv[5]);
   params.PREF_N    = (uint32_t) atoi(argv[6]);
   params.PREF_M    = (uint32_t) atoi(argv[7]);
   trace_file       = argv[8];

   // Open the trace file for reading.
   fp = fopen(trace_file, "r");
   if (fp == (FILE *) NULL) {
      // Exit with an error if file open failed.
      printf("Error: Unable to open file %s\n", trace_file);
      exit(EXIT_FAILURE);
   }
    
   // Print simulator configuration.
   printf("===== Simulator configuration =====\n");
   printf("BLOCKSIZE:  %u\n", params.BLOCKSIZE);
   printf("L1_SIZE:    %u\n", params.L1_SIZE);
   printf("L1_ASSOC:   %u\n", params.L1_ASSOC);
   printf("L2_SIZE:    %u\n", params.L2_SIZE);
   printf("L2_ASSOC:   %u\n", params.L2_ASSOC);
   printf("PREF_N:     %u\n", params.PREF_N);
   printf("PREF_M:     %u\n", params.PREF_M);
   printf("trace_file: %s\n", trace_file);
   printf("\n");

   //instantiation of L1 and L2
   Cache* L1;
   Cache* L2 = nullptr;
   if (params.L2_SIZE == 0) {
      L1 = new Cache(params.L1_SIZE, params.BLOCKSIZE, params.L1_ASSOC, params.PREF_N, params.PREF_M);
   } else {
      L2 = new Cache(params.L2_SIZE, params.BLOCKSIZE, params.L2_ASSOC, params.PREF_N, params.PREF_M);
      L1 = new Cache(params.L1_SIZE, params.BLOCKSIZE, params.L1_ASSOC, 0, 0);
      L1->set_next_cache(L2);
   }

   // Read requests from the trace file and echo them back.
   while (fscanf(fp, "%c %x\n", &rw, &addr) == 2) {	// Stay in the loop if fscanf() successfully parsed two tokens as specified.
      // if (rw == 'r')
      //    printf("r %x\n", addr);
      // else if (rw == 'w')
      //    printf("w %x\n", addr);
      // else {
      //    printf("Error: Unknown request type %c.\n", rw);
	   //    exit(EXIT_FAILURE);
      // }

      /////////////////////////////////////////////////////
      // Issue the request to the L1 cache instance here //
      L1->handle_request(rw, addr);
      /////////////////////////////////////////////////////
   }

   // Print L1 cache contents
   printf("===== L1 contents =====\n");
   for (int i = 0; i < L1->get_sets(); i++) {
      L1->print_cache(i);
   }

   // Print L2 cache contents if it exists
   if (L2 != nullptr) {
      printf("\n");
      printf("===== L2 contents =====\n");
      for (int i = 0; i < L2->get_sets(); i++) {
         L2->print_cache(i);
      }
   }

   if (params.PREF_N > 0) {
      printf("\n");
      if (L2 != nullptr) {
         L2->print_stream_buffers();
      } else {
         L1->print_stream_buffers();
      }
   }

   // Print measurements
   printf("\n");
   printf("===== Measurements =====\n");
   L1->print_measurements_L1();
   
   if (L2 != nullptr) {
      L2->print_measurements_L2(L1->get_writebacks());
      printf("q. memory traffic:             %u\n", L2->get_memory_traffic());
   } else {
      // No L2 - print zeros for L2 measurements
      printf("h. L2 reads (demand):          0\n");
      printf("i. L2 read misses (demand):    0\n");
      printf("j. L2 reads (prefetch):        0\n");
      printf("k. L2 read misses (prefetch):  0\n");
      printf("l. L2 writes:                  0\n");
      printf("m. L2 write misses:            0\n");
      printf("n. L2 miss rate:               0.0000\n");
      printf("o. L2 writebacks:              0\n");
      printf("p. L2 prefetches:              0\n");
      printf("q. memory traffic:             %u\n", L1->get_memory_traffic());
   }

   return(0);
}
