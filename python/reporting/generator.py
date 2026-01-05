import os

def generate_reports(run_id, analysis, base_docs_dir="docs"):
    metadata = analysis.get("metadata", {})
    profiles = metadata.get("failure_profiles", {})
    
    for node_id, profile in profiles.items():
        if profile == "none":
            continue
            
        scenario_name = f"{run_id}_{node_id}_{profile}"
        
        # 1. Field Failure Report
        ffr_path = os.path.join(base_docs_dir, "failure_reports", f"{scenario_name}.md")
        with open(ffr_path, "w") as f:
            f.write(f"# Field Failure Report: {scenario_name}\n\n")
            f.write("## Problem description\n")
            f.write(f"The system exhibited intermittent failures correlated with the `{profile}` profile on {node_id}.\n\n")
            f.write("## Timeline of events\n")
            for t in analysis.get("timeline", [])[-10:]: # last 10 for brevity
                f.write(f"- {t}\n")
            f.write("\n## Observed symptoms\n")
            alarms = [a for a in analysis.get("alarms_raised", []) if str(a.get("node_id")) in node_id or f"node_{a.get('node_id')}" == node_id]
            if alarms:
                f.write(f"Aggregator raised alarms: {', '.join(set(a.get('alarm_type', '') for a in alarms))}\n\n")
            else:
                f.write("No alarms were raised by the aggregator (Missed Detection!).\n\n")
                
            f.write("## Operational impact\n")
            f.write("Degraded perimeter surveillance capability. Potential for false dispatches or missed intrusions.\n\n")
            f.write("## Reproduction steps\n")
            f.write(f"Run the simulation with `failure_profile: {profile}` for {node_id}.\n")

        # 2. Root Cause Analysis
        rca_path = os.path.join(base_docs_dir, "rca", f"{scenario_name}.md")
        with open(rca_path, "w") as f:
            f.write(f"# Root Cause Analysis: {scenario_name}\n\n")
            f.write("## Symptom vs cause separation\n")
            f.write("- **Symptom:** Alarms triggered at the aggregator console.\n")
            f.write(f"- **Cause:** Node fault injection matching profile `{profile}`.\n\n")
            
            f.write("## Evidence citations\n")
            # Find evidence
            injections = [i for i in analysis.get("ground_truth_injections", []) if i.get("_source") == node_id]
            if injections:
                inj = injections[0]
                f.write(f"- Log line {inj.get('_line')} in `{node_id}_log.jsonl`: Injected `{inj.get('event')}`.\n\n")
            else:
                f.write("- Clock drift is continuous and evidenced by metadata configuration.\n\n")
                
            f.write("## 5-Whys analysis\n")
            f.write("1. **Why did the aggregator alarm?** Because the data CRC failed / node timed out / clock desynced / value spiked.\n")
            f.write(f"2. **Why did that happen?** Because `{profile}` was active on the node.\n")
            f.write("3. **Why did the node act that way?** Simulated hardware/network fault.\n")
            f.write("4. **Why didn't the system handle it gracefully?** The system handles it by alarming, but requires CAPA to mitigate further or fix false alarms.\n")
            f.write("5. **Why?** Lack of resilience / filtering in the aggregator logic.\n\n")
            
            f.write("## Confirmed root cause\n")
            f.write(f"The root cause is traced to the physical or environmental anomaly simulated by `{profile}`.\n")

        # 3. Corrective Action Plan
        capa_path = os.path.join(base_docs_dir, "capa", f"{scenario_name}.md")
        with open(capa_path, "w") as f:
            f.write(f"# Corrective Action Plan: {scenario_name}\n\n")
            f.write("## Immediate mitigation\n")
            f.write("Restart the associated sensor node or dispatch technician to check hardware.\n\n")
            f.write("## Design correction\n")
            if "dropout" in profile:
                f.write("Implement local buffering on the node and retransmission of critical frames.\n\n")
            elif "drift" in profile:
                f.write("Implement NTP/PTP based continuous time synchronization instead of relying on local oscillators.\n\n")
            elif "corruption" in profile:
                f.write("Use Forward Error Correction (FEC) or rigorous retries for corrupt UDP payloads.\n\n")
            elif "noise" in profile:
                f.write("Implement a Kalman filter or median filter on the node to reject environmentally induced high-frequency spikes.\n\n")
                
            f.write("## Verification method\n")
            f.write(f"Re-run simulation with `{profile}` after applying the code fix, and verify no false alarms or missed detections occur.\n\n")
            f.write("## Regression prevention\n")
            f.write("Add unit tests and automated HIL (Hardware-In-the-Loop) profiling for this specific failure mode.\n\n")

            f.write("## Requirements Update\n")
            if "dropout" in profile:
                f.write("- **Modified requirement:** The sensor node SHALL buffer up to 5 seconds of frames during network loss.\n")
            elif "drift" in profile:
                f.write("- **Modified requirement:** Nodes SHALL maintain time sync to within 10ms of the aggregator using IEEE 1588 PTP.\n")
            elif "corruption" in profile:
                f.write("- **Modified requirement:** The aggregator SHALL request retransmission for CRC-failed critical packets.\n")
            elif "noise" in profile:
                f.write("- **Modified requirement:** The node SHALL filter payload spikes exceeding 0.5/sec when ambient temp > 35C.\n")
            f.write("- **Rationale:** Improves system resilience against fielding defects.\n")
            f.write(f"- **Trace to failure:** Traced directly to failure RCA-{scenario_name}.\n")

    print(f"Generated reports for run {run_id}.")
