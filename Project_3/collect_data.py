#!/usr/bin/env python3
"""
Simulator Data Collection Script
Runs the processor simulator with various configurations and extracts IPC data to CSV
"""

import subprocess
import re
import csv
import os
import sys

# Configuration parameters for Part A (varying IQ_SIZE)
ROB_SIZE_A = 512  # Fixed ROB size for part A
IQ_SIZES_A = [8, 16, 32, 64, 128, 256]
WIDTHS = [1, 2, 4, 8]
BENCHMARKS = ['val_trace_gcc1', 'val_trace_perl1']

# Configuration for Part B (varying ROB_SIZE with optimized IQ_SIZE)
ROB_SIZES_B = [32, 64, 128, 256, 512]

# Optimized IQ_SIZE per WIDTH (from Part A analysis)
# These will be filled in after Part A completes
OPTIMIZED_IQ = {
    'gcc': {1: 8, 2: 16, 4: 32, 8: 128},
    'perl': {1: 8, 2: 16, 4: 64, 8: 128}
}

# Output CSV files
OUTPUT_CSV_A = 'simulation_results_partA.csv'
OUTPUT_CSV_B = 'simulation_results_partB.csv'

def run_simulator(rob_size, iq_size, width, trace_file):
    """
    Run the simulator with given parameters and extract IPC
    
    Args:
        rob_size: ROB size parameter
        iq_size: IQ size parameter
        width: Pipeline width parameter
        trace_file: Path to trace file
    
    Returns:
        dict with simulation results or None if failed
    """
    cmd = ['./sim', str(rob_size), str(iq_size), str(width), trace_file]
    
    try:
        # Run the simulator (Python 2.7 compatible)
        process = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        stdout, stderr = process.communicate()
        
        # Decode bytes to string for Python 3 compatibility
        if isinstance(stdout, bytes):
            stdout = stdout.decode('utf-8')
        if isinstance(stderr, bytes):
            stderr = stderr.decode('utf-8')
        
        if process.returncode != 0:
            print(f"Error running: {' '.join(cmd)}")
            print(f"stderr: {stderr}")
            return None
        
        # Parse output for key metrics
        output = stdout
        
        # Extract metrics using regex
        instr_count_match = re.search(r'Dynamic Instruction Count\s*=\s*(\d+)', output)
        cycles_match = re.search(r'Cycles\s*=\s*(\d+)', output)
        ipc_match = re.search(r'Instructions Per Cycle \(IPC\)\s*=\s*([\d.]+)', output)
        
        if not (instr_count_match and cycles_match and ipc_match):
            print(f"Warning: Could not parse output for {' '.join(cmd)}")
            return None
        
        return {
            'rob_size': rob_size,
            'iq_size': iq_size,
            'width': width,
            'instructions': int(instr_count_match.group(1)),
            'cycles': int(cycles_match.group(1)),
            'ipc': float(ipc_match.group(1))
        }
        
    except Exception as e:
        print(f"Exception running {' '.join(cmd)}: {e}")
        return None

def run_part_a():
    """Run Part A: Fixed ROB, varying IQ_SIZE"""
    print("=" * 60)
    print("PART A: Large ROB, effect of IQ_SIZE")
    print("=" * 60)
    print(f"ROB_SIZE: {ROB_SIZE_A} (fixed)")
    print(f"IQ_SIZES: {IQ_SIZES_A}")
    print(f"WIDTHS: {WIDTHS}")
    print(f"BENCHMARKS: {BENCHMARKS}")
    print("-" * 60)
    
    results = []
    total_runs = len(BENCHMARKS) * len(IQ_SIZES_A) * len(WIDTHS)
    current_run = 0
    
    for benchmark in BENCHMARKS:
        if not os.path.isfile(benchmark):
            print(f"Skipping {benchmark} (file not found)")
            continue
            
        benchmark_name = benchmark.replace('val_trace_', '').replace('1', '')
        
        for iq_size in IQ_SIZES_A:
            for width in WIDTHS:
                current_run += 1
                print(f"[{current_run}/{total_runs}] Running: ROB={ROB_SIZE_A}, IQ={iq_size}, WIDTH={width}, Benchmark={benchmark_name}...", end=' ')
                
                result = run_simulator(ROB_SIZE_A, iq_size, width, benchmark)
                
                if result:
                    result['benchmark'] = benchmark_name
                    results.append(result)
                    print(f"IPC={result['ipc']:.4f}")
                else:
                    print("FAILED")
    
    # Write results to CSV
    if results:
        print("-" * 60)
        print(f"Writing Part A results to {OUTPUT_CSV_A}...")
        
        with open(OUTPUT_CSV_A, 'w', newline='') as csvfile:
            fieldnames = ['benchmark', 'rob_size', 'iq_size', 'width', 'instructions', 'cycles', 'ipc']
            writer = csv.DictWriter(csvfile, fieldnames=fieldnames)
            
            writer.writeheader()
            for result in results:
                writer.writerow(result)
        
        print(f"Successfully wrote {len(results)} results to {OUTPUT_CSV_A}")
    else:
        print("No Part A results collected!")
        return False
    
    return True

def run_part_b():
    """Run Part B: Varying ROB_SIZE with optimized IQ_SIZE per WIDTH"""
    print("\n" + "=" * 60)
    print("PART B: Varying ROB_SIZE with optimized IQ_SIZE")
    print("=" * 60)
    print(f"ROB_SIZES: {ROB_SIZES_B}")
    print(f"WIDTHS: {WIDTHS}")
    print(f"Using optimized IQ_SIZE per WIDTH from Part A:")
    for bench in ['gcc', 'perl']:
        print(f"  {bench}: {OPTIMIZED_IQ[bench]}")
    print("-" * 60)
    
    results = []
    total_runs = len(BENCHMARKS) * len(ROB_SIZES_B) * len(WIDTHS)
    current_run = 0
    
    for benchmark in BENCHMARKS:
        if not os.path.isfile(benchmark):
            print(f"Skipping {benchmark} (file not found)")
            continue
            
        benchmark_name = benchmark.replace('val_trace_', '').replace('1', '')
        
        for rob_size in ROB_SIZES_B:
            for width in WIDTHS:
                # Use the optimized IQ_SIZE for this benchmark and width
                iq_size = OPTIMIZED_IQ[benchmark_name][width]
                
                current_run += 1
                print(f"[{current_run}/{total_runs}] Running: ROB={rob_size}, IQ={iq_size}, WIDTH={width}, Benchmark={benchmark_name}...", end=' ')
                
                result = run_simulator(rob_size, iq_size, width, benchmark)
                
                if result:
                    result['benchmark'] = benchmark_name
                    results.append(result)
                    print(f"IPC={result['ipc']:.4f}")
                else:
                    print("FAILED")
    
    # Write results to CSV
    if results:
        print("-" * 60)
        print(f"Writing Part B results to {OUTPUT_CSV_B}...")
        
        with open(OUTPUT_CSV_B, 'w', newline='') as csvfile:
            fieldnames = ['benchmark', 'rob_size', 'iq_size', 'width', 'instructions', 'cycles', 'ipc']
            writer = csv.DictWriter(csvfile, fieldnames=fieldnames)
            
            writer.writeheader()
            for result in results:
                writer.writerow(result)
        
        print(f"Successfully wrote {len(results)} results to {OUTPUT_CSV_B}")
    else:
        print("No Part B results collected!")
        return False
    
    return True

def print_summary(results_a, results_b):
    """Print summary statistics"""
    print("\n" + "=" * 60)
    print("SUMMARY")
    print("=" * 60)
    
    print("\nPART A: IQ_SIZE variation (ROB=512)")
    for benchmark in BENCHMARKS:
        benchmark_name = benchmark.replace('val_trace_', '').replace('1', '')
        benchmark_results = [r for r in results_a if r['benchmark'] == benchmark_name]
        
        if benchmark_results:
            print(f"\n{benchmark_name.upper()}:")
            max_ipc = max(r['ipc'] for r in benchmark_results)
            min_ipc = min(r['ipc'] for r in benchmark_results)
            print(f"  Max IPC: {max_ipc:.4f}")
            print(f"  Min IPC: {min_ipc:.4f}")
            print(f"  IPC Range: {max_ipc - min_ipc:.4f}")
    
    print("\nPART B: ROB_SIZE variation (optimized IQ per WIDTH)")
    for benchmark in BENCHMARKS:
        benchmark_name = benchmark.replace('val_trace_', '').replace('1', '')
        benchmark_results = [r for r in results_b if r['benchmark'] == benchmark_name]
        
        if benchmark_results:
            print(f"\n{benchmark_name.upper()}:")
            max_ipc = max(r['ipc'] for r in benchmark_results)
            min_ipc = min(r['ipc'] for r in benchmark_results)
            print(f"  Max IPC: {max_ipc:.4f}")
            print(f"  Min IPC: {min_ipc:.4f}")
            print(f"  IPC Range: {max_ipc - min_ipc:.4f}")

def main():
    """Main function to run all simulations and collect data"""
    
    # Check if simulator exists
    if not os.path.isfile('./sim'):
        print("Error: ./sim executable not found!")
        print("Please compile the simulator first using 'make'")
        sys.exit(1)
    
    # Check if trace files exist
    for benchmark in BENCHMARKS:
        if not os.path.isfile(benchmark):
            print(f"Warning: {benchmark} not found!")
    
    # Run Part A
    if not run_part_a():
        sys.exit(1)
    
    # Load Part A results for summary
    results_a = []
    with open(OUTPUT_CSV_A, 'r') as csvfile:
        reader = csv.DictReader(csvfile)
        for row in reader:
            results_a.append(row)
    
    # Run Part B
    if not run_part_b():
        sys.exit(1)
    
    # Load Part B results for summary
    results_b = []
    with open(OUTPUT_CSV_B, 'r') as csvfile:
        reader = csv.DictReader(csvfile)
        for row in reader:
            results_b.append(row)
    
    # Print summary
    print_summary(results_a, results_b)
    
    print("\n" + "=" * 60)
    print("ALL SIMULATIONS COMPLETE")
    print("=" * 60)
    print(f"Part A data: {OUTPUT_CSV_A}")
    print(f"Part B data: {OUTPUT_CSV_B}")

if __name__ == "__main__":
    main()