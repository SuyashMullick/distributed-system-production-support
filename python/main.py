import sys
import os
from analysis.analyzer import load_run, analyze_run
from reporting.generator import generate_reports
from fmea_fta.generator import generate_fmea_fta

def main():
    if len(sys.argv) < 2:
        print("Usage: python main.py <run_id>")
        sys.exit(1)
        
    run_id = sys.argv[1]
    
    # Generate FMEA and FTA statically
    docs_dir = os.path.join(os.path.dirname(__file__), "..", "docs")
    generate_fmea_fta(base_docs_dir=docs_dir)
    
    try:
        runs_dir = os.path.join(os.path.dirname(__file__), "..", "runs")
        run_data = load_run(run_id, base_dir=runs_dir)
        analysis = analyze_run(run_data)
        generate_reports(run_id, analysis, base_docs_dir=docs_dir)
        print("Pipeline execution complete.")
    except Exception as e:
        print(f"Error processing run {run_id}: {e}")

if __name__ == "__main__":
    main()
