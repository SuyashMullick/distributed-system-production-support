#include <iostream>
#include <fstream>
#include <chrono>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <nlohmann/json.hpp>
#include "common/network.hpp"
#include "common/schema.hpp"

using json = nlohmann::json;
using clock_type = std::chrono::steady_clock;

uint64_t current_time_ns() {
    auto now = clock_type::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

struct NodeState {
    uint64_t last_seen_ns = 0;
    uint32_t last_seq_frame = 0;
    uint32_t last_seq_hb = 0;
    std::vector<uint64_t> crc_failure_times;
    std::vector<uint64_t> msg_times;
    
    // time differences for sync
    int64_t last_time_diff_ns = 0;
    
    bool alarm_active = false;
};

int main(int argc, char** argv) {
    int port = 5000;
    if (argc > 1) {
        port = std::stoi(argv[1]);
    }
    
    std::string run_id = "default_run";
    if (auto env = std::getenv("RUN_ID")) {
        run_id = env;
    }
    
    std::ofstream agg_log("runs/" + run_id + "/aggregator_log.jsonl", std::ios::app);
    if (!agg_log.is_open()) {
        std::cerr << "Warning: Could not open agg log file. Path might be absent. Logging to aggregator_stdout.jsonl" << std::endl;
        agg_log.open("aggregator_log.jsonl", std::ios::app);
    }
    
    auto log_event = [&](const json& event) {
        json e = event;
        e["timestamp_ns"] = current_time_ns();
        e["component"] = "aggregator";
        e["run_id"] = run_id;
        agg_log << e.dump() << "\n";
        agg_log.flush();
    };
    
    log_event({{"event", "aggregator_started"}});
    
    common::UdpSocket sock;
    sock.bind("0.0.0.0", port);
    sock.set_non_blocking(true);
    
    std::unordered_map<uint32_t, NodeState> nodes;
    
    uint64_t last_alarm_check = current_time_ns();
    
    while (true) {
        uint64_t now = current_time_ns();
        
        std::string msg = sock.receive(10); // 10ms timeout
        if (!msg.empty()) {
            bool crc_ok = false;
            json j;
            try {
                j = json::parse(msg);
                crc_ok = common::validate_crc32(j);
            } catch (...) {
                log_event({{"event", "parse_error"}, {"raw_msg_size", msg.size()}});
                continue; // Can't even read node_id
            }
            
            if (!j.contains("node_id") || !j.contains("msg_type")) {
                continue; // invalid format
            }
            
            uint32_t node_id = j["node_id"];
            auto& state = nodes[node_id];
            state.last_seen_ns = now;
            
            // Sliding window tracking
            state.msg_times.push_back(now);
            if (!crc_ok) {
                state.crc_failure_times.push_back(now);
            }
            
            std::string msg_type = j["msg_type"];
            
            if (msg_type == "sensor_frame") {
                uint32_t seq = j.value("seq", 0);
                uint64_t node_time_ns = j.value("node_time_ns", 0ULL);
                double payload_value = j.value("payload_value", 0.0);
                double temp = j.value("temperature_c", 0.0);
                
                state.last_time_diff_ns = static_cast<int64_t>(node_time_ns) - static_cast<int64_t>(now);
                
                json evt = {
                    {"event_type", "sensor_frame_received"},
                    {"node_id", node_id},
                    {"seq", seq},
                    {"node_time_ns", node_time_ns},
                    {"recv_time_ns", now},
                    {"crc_valid", crc_ok},
                    {"payload_value", payload_value},
                    {"alarm_active", state.alarm_active}
                };
                log_event(evt);
                
                // Env noise false alarm detection logic
                if (payload_value > 1.0 && temp > 35.0) {
                    if (!state.alarm_active) {
                        log_event({{"event", "ALARM"}, {"alarm_type", "ENV_FALSE_ALARM"}, {"node_id", node_id}});
                    }
                }
                
            } else if (msg_type == "heartbeat") {
                json evt = j;
                evt["event_type"] = "heartbeat_received";
                evt["recv_time_ns"] = now;
                evt["crc_valid"] = crc_ok;
                log_event(evt);
            }
        }
        
        // Alarm checks at 10Hz
        if (now - last_alarm_check > 100000000ULL) {
            last_alarm_check = now;
            
            for (auto& [nid, state] : nodes) {
                auto cutoff = now - 10000000000ULL; // 10s
                state.msg_times.erase(std::remove_if(state.msg_times.begin(), state.msg_times.end(),
                    [cutoff](uint64_t t) { return t < cutoff; }), state.msg_times.end());
                state.crc_failure_times.erase(std::remove_if(state.crc_failure_times.begin(), state.crc_failure_times.end(),
                    [cutoff](uint64_t t) { return t < cutoff; }), state.crc_failure_times.end());
                    
                if (now - state.last_seen_ns > 2000000000ULL) { // 2 seconds
                    if (!state.alarm_active) {
                        state.alarm_active = true;
                        log_event({{"event", "ALARM"}, {"alarm_type", "NODE_DROPOUT"}, {"node_id", nid}});
                    }
                } else {
                    state.alarm_active = false;
                }
                
                if (state.msg_times.size() > 0) {
                    double fail_rate = static_cast<double>(state.crc_failure_times.size()) / state.msg_times.size();
                    if (fail_rate > 0.05) {
                        log_event({{"event", "ALARM"}, {"alarm_type", "DATA_CORRUPTION"}, {"node_id", nid}, {"fail_rate", fail_rate}});
                    }
                }
            }
            
            // Check time desync (clock skew > 50ms relative to median)
            if (nodes.size() > 2) {
                std::vector<int64_t> diffs;
                for (const auto& [nid, state] : nodes) {
                    diffs.push_back(state.last_time_diff_ns);
                }
                std::sort(diffs.begin(), diffs.end());
                int64_t median = diffs[diffs.size() / 2];
                for (const auto& [nid, state] : nodes) {
                    if (std::abs(state.last_time_diff_ns - median) > 50000000LL) {
                        log_event({{"event", "ALARM"}, {"alarm_type", "TIME_DESYNC"}, {"node_id", nid}, {"diff_to_median_ns", state.last_time_diff_ns - median}});
                    }
                }
            } else if (nodes.size() == 2) {
                // If only 2 nodes, and difference > 50ms, arbitrary alarm
                auto it = nodes.begin();
                int64_t d1 = it->second.last_time_diff_ns;
                ++it;
                int64_t d2 = it->second.last_time_diff_ns;
                if (std::abs(d1 - d2) > 50000000LL) {
                    for (const auto& [nid, state] : nodes) {
                        log_event({{"event", "ALARM"}, {"alarm_type", "TIME_DESYNC"}, {"node_id", nid}});
                    }
                }
            }
        }
    }
    
    return 0;
}
