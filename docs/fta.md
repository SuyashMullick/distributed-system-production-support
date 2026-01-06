# Fault Tree Analysis (FTA)

```mermaid
graph TD
    TopEvent[System Fails to Detect or False Alarms] --> OR1{OR}
    OR1 --> FalseAlarm[False Intrusion Alarm]
    OR1 --> MissedDetection[Missed Intrusion Detection]
    
    FalseAlarm --> AND1{AND}
    AND1 --> Temp[High Temperature > 35C]
    AND1 --> Noise[Unfiltered Sensor Noise]
    
    MissedDetection --> OR2{OR}
    OR2 --> Drop[Sensor Dropout > 2s]
    OR2 --> Sync[Clock Desync > 50ms]
    OR2 --> Corr[Corrupted Packets > 5%]
```
