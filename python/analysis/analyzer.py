import json
import os

def load_run(run_id, base_dir="runs"):
    run_dir = os.path.join(base_dir, run_id)
    metadata_path = os.path.join(run_dir, "run_metadata.json")
    
    if not os.path.exists(metadata_path):
        raise FileNotFoundError(f"Missing metadata for run {run_id}")
        
    with open(metadata_path) as f:
        metadata = json.load(f)
        
    events = []
    
    # Read aggregator log
    agg_log_path = os.path.join(run_dir, "aggregator_log.jsonl")
    if os.path.exists(agg_log_path):
        with open(agg_log_path) as f:
            for line_no, line in enumerate(f, 1):
                if line.strip():
                    evt = json.loads(line)
                    evt["_source"] = "aggregator"
                    evt["_line"] = line_no
                    events.append(evt)
                    
    # Read node logs
    for node_id in metadata.get("failure_profiles", {}).keys():
        node_log_path = os.path.join(run_dir, f"{node_id}_log.jsonl")
        if os.path.exists(node_log_path):
            with open(node_log_path) as f:
                for line_no, line in enumerate(f, 1):
                    if line.strip():
                        evt = json.loads(line)
                        evt["_source"] = node_id
                        evt["_line"] = line_no
                        events.append(evt)
                        
    events.sort(key=lambda x: x.get("timestamp_ns", 0))
    
    return {
        "metadata": metadata,
        "events": events
    }

def analyze_run(run_data):
    """Analyze a run and return detected failures and ground truths."""
    metadata = run_data["metadata"]
    events = run_data["events"]
    
    analysis = {
        "alarms_raised": [],
        "ground_truth_injections": [],
        "timeline": []
    }
    
    for evt in events:
        if evt.get("event") == "ALARM":
            analysis["alarms_raised"].append(evt)
            analysis["timeline"].append(f"[{evt.get('timestamp_ns')}] Aggregator raised ALARM: {evt.get('alarm_type')} for node {evt.get('node_id')}")
        
        # Check ground truth events injected by nodes
        if evt.get("_source").startswith("node_"):
            if evt.get("event") in ["dropout_started", "environmental_spike_injected", "packet_corrupted", "hb_corrupted"]:
                analysis["ground_truth_injections"].append(evt)
                analysis["timeline"].append(f"[{evt.get('timestamp_ns')}] Node {evt.get('node_id')} injected fault: {evt.get('event')}")
                
    return analysis
