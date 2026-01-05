import os

def generate_fmea_fta(base_docs_dir="docs"):
    fmea_path = os.path.join(base_docs_dir, "fmea.md")
    with open(fmea_path, "w") as f:
        f.write("# Failure Mode and Effects Analysis (FMEA)\n\n")
        f.write("| Failure mode | Cause | Effect | Detection method | Severity (1-5) | Occurrence (1-5) | Detection (1-5) | RPN | Mitigation |\n")
        f.write("|--------------|-------|--------|------------------|----------------|------------------|-----------------|-----|------------|\n")
        f.write("| Sensor Dropout | Network/Power glitch | Temporary loss of vision | Heartbeat timeout (`NODE_DROPOUT`) | 4 | 3 | 1 | 12 | Node-side buffering |\n")
        f.write("| Clock Drift | Oscillator degradation | Cross-node sync fails | Clock skew check (`TIME_DESYNC`) | 3 | 4 | 2 | 24 | PTP Time sync |\n")
        f.write("| Corrupted Packets | EMI/Link noise | Data loss | CRC32 check (`DATA_CORRUPTION`) | 3 | 3 | 1 | 9 | UDP Retries / FEC |\n")
        f.write("| Environmental Noise | High Temp (>35C) | False intrusion alarms | Payload & Temp correlation (`ENV_FALSE_ALARM`)| 4 | 2 | 2 | 16 | Signal filtering |\n")
        
    fta_path = os.path.join(base_docs_dir, "fta.md")
    with open(fta_path, "w") as f:
        f.write("# Fault Tree Analysis (FTA)\n\n")
        f.write("```mermaid\n")
        f.write("graph TD\n")
        f.write("    TopEvent[System Fails to Detect or False Alarms] --> OR1{OR}\n")
        f.write("    OR1 --> FalseAlarm[False Intrusion Alarm]\n")
        f.write("    OR1 --> MissedDetection[Missed Intrusion Detection]\n")
        f.write("    \n")
        f.write("    FalseAlarm --> AND1{AND}\n")
        f.write("    AND1 --> Temp[High Temperature > 35C]\n")
        f.write("    AND1 --> Noise[Unfiltered Sensor Noise]\n")
        f.write("    \n")
        f.write("    MissedDetection --> OR2{OR}\n")
        f.write("    OR2 --> Drop[Sensor Dropout > 2s]\n")
        f.write("    OR2 --> Sync[Clock Desync > 50ms]\n")
        f.write("    OR2 --> Corr[Corrupted Packets > 5%]\n")
        f.write("```\n")
        
    lessons_path = os.path.join(base_docs_dir, "lessons_learned.md")
    with open(lessons_path, "w") as f:
        f.write("# Lessons Learned Log\n\n")
        f.write("1. **2026-02-23**: Initial simulations revealed that basic POSIX UDP drops and bit-flips can cause high false-alarm rates if CRC failures are not tolerated properly.\n")
        f.write("2. **2026-02-23**: Environmental noise strongly correlates with hardware temperature, requiring software-side moving-average filters.\n")

    print("Generated static FMEA and FTA.")
