# Failure Mode and Effects Analysis (FMEA)

| Failure mode | Cause | Effect | Detection method | Severity (1-5) | Occurrence (1-5) | Detection (1-5) | RPN | Mitigation |
|--------------|-------|--------|------------------|----------------|------------------|-----------------|-----|------------|
| Sensor Dropout | Network/Power glitch | Temporary loss of vision | Heartbeat timeout (`NODE_DROPOUT`) | 4 | 3 | 1 | 12 | Node-side buffering |
| Clock Drift | Oscillator degradation | Cross-node sync fails | Clock skew check (`TIME_DESYNC`) | 3 | 4 | 2 | 24 | PTP Time sync |
| Corrupted Packets | EMI/Link noise | Data loss | CRC32 check (`DATA_CORRUPTION`) | 3 | 3 | 1 | 9 | UDP Retries / FEC |
| Environmental Noise | High Temp (>35C) | False intrusion alarms | Payload & Temp correlation (`ENV_FALSE_ALARM`)| 4 | 2 | 2 | 16 | Signal filtering |
