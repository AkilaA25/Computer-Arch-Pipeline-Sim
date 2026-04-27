import subprocess
import csv
import os
from collections import defaultdict

# Configuration
SIMULATOR = "sim.exe"  # For x64 Native Windows
TRACES = ["gcc_trace.txt", "jpeg_trace.txt", "perl_trace.txt"]
OUTPUT_DIR = "results"

# Create output directory
os.makedirs(OUTPUT_DIR, exist_ok=True)

def run_simulator(predictor_type, params, trace_file):
    """
    Run the simulator and parse the misprediction rate.
    Returns: (predictions, mispredictions, misprediction_rate)
    """
    if predictor_type == "bimodal":
        cmd = [SIMULATOR, "bimodal", str(params['M2']), trace_file]
    elif predictor_type == "gshare":
        cmd = [SIMULATOR, "gshare", str(params['M1']), str(params['N']), trace_file]
    elif predictor_type == "hybrid":
        cmd = [SIMULATOR, "hybrid", str(params['K']), str(params['M1']), 
               str(params['N']), str(params['M2']), trace_file]
    else:
        raise ValueError(f"Unknown predictor type: {predictor_type}")
    
    try:
        result = subprocess.run(cmd, capture_output=True, text=True, timeout=300, shell=True)
        output = result.stdout
        
        # Parse the output
        predictions = None
        mispredictions = None
        misp_rate = None
        
        for line in output.split('\n'):
            if "number of predictions:" in line:
                predictions = int(line.split(':')[1].strip())
            elif "number of mispredictions:" in line:
                mispredictions = int(line.split(':')[1].strip())
            elif "misprediction rate:" in line:
                # Extract percentage (e.g., "12.34%")
                misp_rate = float(line.split(':')[1].strip().replace('%', ''))
        
        return predictions, mispredictions, misp_rate
    
    except subprocess.TimeoutExpired:
        print(f"Timeout for command: {' '.join(cmd)}")
        return None, None, None
    except Exception as e:
        print(f"Error running command {' '.join(cmd)}: {e}")
        return None, None, None


def experiment_bimodal():
    """
    Part 1(b): Bimodal predictor for different sizes (7 ≤ m ≤ 20)
    """
    print("\n=== Running Bimodal Experiments ===")
    
    results = defaultdict(list)
    
    for trace in TRACES:
        if not os.path.exists(trace):
            print(f"Skipping {trace} (file not found)")
            continue
            
        print(f"\nProcessing {trace}...")
        trace_name = trace.replace('_trace.txt', '')
        
        for m in range(7, 21):  # m = 7 to 20
            print(f"  m={m}...", end='', flush=True)
            _, _, misp_rate = run_simulator('bimodal', {'M2': m}, trace)
            
            if misp_rate is not None:
                results[trace_name].append({
                    'm': m,
                    'misprediction_rate': misp_rate
                })
                print(f" {misp_rate:.2f}%")
            else:
                print(" FAILED")
    
    # Write results to CSV
    for trace_name, data in results.items():
        filename = os.path.join(OUTPUT_DIR, f"bimodal_{trace_name}.csv")
        with open(filename, 'w', newline='') as f:
            writer = csv.DictWriter(f, fieldnames=['m', 'misprediction_rate'])
            writer.writeheader()
            writer.writerows(data)
        print(f"\nSaved {filename}")
    
    return results


def experiment_gshare():
    """
    Part 2(b): Gshare predictor for different sizes (7 ≤ m ≤ 20)
    For each m, sweep n from 0 to m
    """
    print("\n=== Running Gshare Experiments ===")
    
    results = []
    trace = "gcc_trace.txt"
    
    if not os.path.exists(trace):
        print(f"ERROR: {trace} not found!")
        return results
    
    print(f"\nProcessing {trace}...")
    total_runs = sum(range(8, 22))  # Total number of runs
    current_run = 0
    
    for m in range(7, 21):  # m = 7 to 20
        print(f"\nm={m}:")
        for n in range(0, m + 1):  # n = 0 to m
            current_run += 1
            print(f"  n={n} [{current_run}/{total_runs}]...", end='', flush=True)
            _, _, misp_rate = run_simulator('gshare', {'M1': m, 'N': n}, trace)
            
            if misp_rate is not None:
                results.append({
                    'm': m,
                    'n': n,
                    'misprediction_rate': misp_rate
                })
                print(f" {misp_rate:.2f}%")
            else:
                print(" FAILED")
    
    # Write results to CSV
    filename = os.path.join(OUTPUT_DIR, "gshare_gcc.csv")
    with open(filename, 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=['m', 'n', 'misprediction_rate'])
        writer.writeheader()
        writer.writerows(results)
    print(f"\nSaved {filename}")
    
    return results


def analyze_bimodal(results):
    """
    Generate analysis for bimodal experiments
    """
    print("\n=== Bimodal Analysis ===")
    
    analysis = {}
    for trace_name, data in results.items():
        if not data:
            continue
            
        # Find minimum misprediction rate
        min_entry = min(data, key=lambda x: x['misprediction_rate'])
        
        analysis[trace_name] = {
            'min_m': min_entry['m'],
            'min_misp_rate': min_entry['misprediction_rate']
        }
        
        print(f"\n{trace_name}:")
        print(f"  Minimum m: {min_entry['m']}")
        print(f"  Minimum misprediction rate: {min_entry['misprediction_rate']:.2f}%")
    
    # Save analysis
    filename = os.path.join(OUTPUT_DIR, "bimodal_analysis.txt")
    with open(filename, 'w') as f:
        f.write("BIMODAL ANALYSIS\n")
        f.write("=" * 50 + "\n\n")
        for trace_name, info in analysis.items():
            f.write(f"{trace_name}:\n")
            f.write(f"  Minimum m = {info['min_m']}\n")
            f.write(f"  Minimum misprediction rate = {info['min_misp_rate']:.2f}%\n\n")
    
    print(f"\nSaved {filename}")
    return analysis


def analyze_gshare(results):
    """
    Generate analysis for gshare experiments
    """
    print("\n=== Gshare Analysis ===")
    
    if not results:
        print("No gshare results to analyze")
        return []
    
    # Group by m
    by_m = defaultdict(list)
    for entry in results:
        by_m[entry['m']].append(entry)
    
    analysis = []
    
    print("\nTable for Report:")
    print("m\tBest n\tBest Rate\tBimodal Rate")
    print("-" * 50)
    
    for m in sorted(by_m.keys()):
        entries = by_m[m]
        
        # Find minimum for this m
        min_entry = min(entries, key=lambda x: x['misprediction_rate'])
        
        # Find bimodal (n=0) entry
        bimodal_entry = next((e for e in entries if e['n'] == 0), None)
        
        info = {
            'm': m,
            'best_n': min_entry['n'],
            'best_misp_rate': min_entry['misprediction_rate'],
            'bimodal_misp_rate': bimodal_entry['misprediction_rate'] if bimodal_entry else None
        }
        
        analysis.append(info)
        
        print(f"{m}\t{info['best_n']}\t{info['best_misp_rate']:.2f}%\t\t{info['bimodal_misp_rate']:.2f}%" if info['bimodal_misp_rate'] else "N/A")
    
    # Save analysis
    filename = os.path.join(OUTPUT_DIR, "gshare_analysis.csv")
    with open(filename, 'w', newline='') as f:
        writer = csv.DictWriter(f, fieldnames=['m', 'best_n', 'best_misp_rate', 'bimodal_misp_rate'])
        writer.writeheader()
        writer.writerows(analysis)
    print(f"\nSaved {filename}")
    
    # Find overall best configurations
    best_bimodal = min((a for a in analysis if a['bimodal_misp_rate']), 
                       key=lambda x: x['bimodal_misp_rate'])
    best_gshare = min(analysis, key=lambda x: x['best_misp_rate'])
    
    print("\n=== Overall Best Configurations ===")
    print(f"Best bimodal: m={best_bimodal['m']}, misp. rate={best_bimodal['bimodal_misp_rate']:.2f}%")
    print(f"Best gshare: m={best_gshare['m']}, n={best_gshare['best_n']}, misp. rate={best_gshare['best_misp_rate']:.2f}%")
    
    # Save summary
    filename = os.path.join(OUTPUT_DIR, "gshare_summary.txt")
    with open(filename, 'w') as f:
        f.write("GSHARE ANALYSIS SUMMARY\n")
        f.write("=" * 50 + "\n\n")
        f.write(f"Best bimodal: m={best_bimodal['m']}, misp. rate={best_bimodal['bimodal_misp_rate']:.2f}%\n")
        f.write(f"Best gshare: m={best_gshare['m']}, n={best_gshare['best_n']}, misp. rate={best_gshare['best_misp_rate']:.2f}%\n")
    
    return analysis


def generate_plots():
    """
    Generate matplotlib plots from the CSV data
    """
    try:
        import matplotlib.pyplot as plt
        import pandas as pd
    except ImportError:
        print("\nMatplotlib not available. Install with: pip install matplotlib pandas")
        print("CSV files have been generated. You can plot them manually in Excel.")
        return
    
    print("\n=== Generating Plots ===")
    
    # Plot 1: Bimodal for each benchmark
    for trace in ["gcc", "jpeg", "perl"]:
        filename = os.path.join(OUTPUT_DIR, f"bimodal_{trace}.csv")
        if not os.path.exists(filename):
            continue
        
        df = pd.read_csv(filename)
        
        plt.figure(figsize=(10, 6))
        plt.plot(df['m'], df['misprediction_rate'], marker='o', linewidth=2, markersize=8)
        plt.xlabel('m (table size = 2^m)', fontsize=12)
        plt.ylabel('Misprediction Rate (%)', fontsize=12)
        plt.title(f'{trace}, bimodal', fontsize=14, fontweight='bold')
        plt.grid(True, alpha=0.3)
        plt.xticks(range(7, 21))
        
        plot_filename = os.path.join(OUTPUT_DIR, f"plot_bimodal_{trace}.png")
        plt.savefig(plot_filename, dpi=300, bbox_inches='tight')
        print(f"Saved {plot_filename}")
        plt.close()
    
    # Plot 2: Gshare for gcc
    filename = os.path.join(OUTPUT_DIR, "gshare_gcc.csv")
    if os.path.exists(filename):
        df = pd.read_csv(filename)
        
        plt.figure(figsize=(14, 8))
        
        # Plot one curve for each m
        colors = plt.cm.tab20(range(14))
        for idx, m in enumerate(range(7, 21)):
            data = df[df['m'] == m]
            plt.plot(data['n'], data['misprediction_rate'], 
                    marker='o', label=f'm={m}', linewidth=1.5, 
                    color=colors[idx], markersize=5)
        
        plt.xlabel('n (global history length)', fontsize=12)
        plt.ylabel('Misprediction Rate (%)', fontsize=12)
        plt.title('gcc, gshare', fontsize=14, fontweight='bold')
        plt.legend(bbox_to_anchor=(1.05, 1), loc='upper left', fontsize=10, ncol=2)
        plt.grid(True, alpha=0.3)
        plt.xticks(range(0, 21))
        
        plot_filename = os.path.join(OUTPUT_DIR, "plot_gshare_gcc.png")
        plt.savefig(plot_filename, dpi=300, bbox_inches='tight')
        print(f"Saved {plot_filename}")
        plt.close()


def main():
    print("=" * 60)
    print("Branch Predictor Experiment Runner (x64 Native Windows)")
    print("=" * 60)
    
    # Check if simulator exists
    if not os.path.exists(SIMULATOR):
        print(f"\nERROR: Simulator '{SIMULATOR}' not found!")
        print("Please compile your simulator first:")
        print("  cl /O2 /EHsc sim_bp.cc branch_predictor.cpp /Fe:sim.exe")
        return
    
    # Check if trace files exist
    available_traces = [t for t in TRACES if os.path.exists(t)]
    missing_traces = [t for t in TRACES if not os.path.exists(t)]
    
    if missing_traces:
        print(f"\nWARNING: Missing trace files: {', '.join(missing_traces)}")
    
    if not available_traces:
        print("\nERROR: No trace files found!")
        return
    
    print(f"\nAvailable traces: {', '.join(available_traces)}")
    print(f"\nThis will run approximately:")
    print(f"  - {len(available_traces) * 14} bimodal experiments")
    print(f"  - 203 gshare experiments")
    print(f"\nEstimated time: 10-30 minutes depending on trace size\n")
    
    input("Press Enter to start experiments...")
    
    # Run experiments
    bimodal_results = experiment_bimodal()
    gshare_results = experiment_gshare()
    
    # Analyze results
    if bimodal_results:
        analyze_bimodal(bimodal_results)
    
    if gshare_results:
        analyze_gshare(gshare_results)
    
    # Generate plots
    generate_plots()
    
    print("\n" + "=" * 60)
    print("All experiments completed!")
    print(f"Results saved in '{OUTPUT_DIR}\\' directory")
    print("\nGenerated files:")
    for file in os.listdir(OUTPUT_DIR):
        print(f"  - {file}")


if __name__ == "__main__":
    main()