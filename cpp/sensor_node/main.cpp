#include <iostream>
#include <fstream>
#include <chrono>
#include <thread>
#include <random>
#include <cmath>
#include <nlohmann/json.hpp>
#include "common/network.hpp"
#include "common/schema.hpp"

using json = nlohmann::json;
using clock_type = std::chrono::steady_clock;

// Global RNG
std::random_device rd;
std::mt19937 gen(rd());

uint64_t current_time_ns() {
    auto now = clock_type::now();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch()).count();
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <config.json>" << std::endl;
        return 1;
    }
    
    std::string config_path = argv[1];
    std::ifstream config_file(config_path);
    if (!config_file.is_open()) {
        std::cerr << "Failed to open config: " << config_path << std::endl;
        return 1;
    }
    
    json config;
    config_file >> config;
    
    uint32_t node_id = config.value("node_id", 0);
    std::string udp_target_ip = config.value("udp_target_ip", "127.0.0.1");
    int udp_target_port = config.value("udp_target_port", 5000);
    double frame_rate_hz = config.value("frame_rate_hz", 10.0);
    double heartbeat_rate_hz = config.value("heartbeat_rate_hz", 1.0);
    int64_t initial_clock_offset_ns = config.value("initial_clock_offset_ns", 0LL);
    std::string failure_profile = config.value("failure_profile", "none");
    
    // We also need `run_id` to log consistently, let's just accept it optionally as env var or default
    std::string run_id = "default_run";
    if (auto env = std::getenv("RUN_ID")) {
        run_id = env;
    }
    
    // For logging, write to a node specific ground truth log
    std::ofstream node_log("runs/" + run_id + "/node_" + std::to_string(node_id) + "_log.jsonl", std::ios::app);
    if (!node_log.is_open()) {
        std::cerr << "Warning: Could not open node log file. Path might be absent. Logging to node_stdout.jsonl" << std::endl;
        node_log.open("node_" + std::to_string(node_id) + "_log.jsonl", std::ios::app);
    }
    
    auto log_event = [&](const json& event) {
        json e = event;
        e["timestamp_ns"] = current_time_ns();
        e["component"] = "sensor_node_" + std::to_string(node_id);
        e["run_id"] = run_id;
        node_log << e.dump() << "\n";
        node_log.flush();
    };
    
    log_event({{"event", "node_started"}, {"config", config}});
    
    common::UdpSocket sock;
    
    uint64_t frame_interval_ns = static_cast<uint64_t>(1e9 / frame_rate_hz);
    uint64_t hb_interval_ns = static_cast<uint64_t>(1e9 / heartbeat_rate_hz);
    
    uint64_t start_time = current_time_ns();
    uint64_t next_frame_time = start_time + frame_interval_ns;
    uint64_t next_hb_time = start_time + hb_interval_ns;
    
    uint32_t seq_frames = 0;
    uint32_t seq_hb = 0;
    
    // State for failure models
    bool in_dropout = false;
    uint64_t dropout_end_time = 0;
    
    std::uniform_real_distribution<> dis(0.0, 1.0);
    std::uniform_real_distribution<> dropout_duration(0.5, 3.0);
    std::normal_distribution<> noise_dist(0.0, 0.1);    // normal payload noise
    std::normal_distribution<> temp_var(35.0, 5.0); // ambient temp
    
    double drift_ppm = 0.0;
    if (failure_profile == "clock_drift_low") drift_ppm = 50.0;
    else if (failure_profile == "clock_drift_high") drift_ppm = 200.0;

    auto get_node_time = [&](uint64_t real_time_ns) -> uint64_t {
        // time delta from start
        uint64_t dt = real_time_ns - start_time;
        // apply drift
        uint64_t drifted_dt = dt + static_cast<uint64_t>(dt * (drift_ppm / 1e6));
        return start_time + initial_clock_offset_ns + drifted_dt;
    };
    
    while (true) {
        uint64_t now = current_time_ns();
        
        // Dropout logic (0.05 prob per second). We evaluate this once per second or appropriately.
        // Let's evaluate continuously with scaled probability for the loop time. We'll simply check at 10Hz frame timing.
        
        if (now >= next_frame_time) {
            // Check for dropout trigger (prob = 0.05 / frame_rate)
            if (failure_profile == "dropout" && !in_dropout) {
                if (dis(gen) < (0.05 / frame_rate_hz)) {
                    in_dropout = true;
                    double dur = dropout_duration(gen);
                    dropout_end_time = now + static_cast<uint64_t>(dur * 1e9);
                    log_event({{"event", "dropout_started"}, {"duration_s", dur}});
                }
            }
            if (in_dropout && now >= dropout_end_time) {
                in_dropout = false;
                log_event({{"event", "dropout_ended"}});
            }
            
            if (!in_dropout) {
                common::SensorFrame frame;
                frame.node_id = node_id;
                frame.seq = ++seq_frames;
                frame.node_time_ns = get_node_time(now);
                
                frame.temperature_c = 20.0 + noise_dist(gen)*10; // Simple temp simulation
                
                // Environmental noise failure
                double payload = std::abs(std::sin(now / 1e9)); // normal signal
                if (failure_profile == "environmental_noise") {
                    frame.temperature_c = temp_var(gen);
                    if (frame.temperature_c > 35.0) {
                        std::uniform_real_distribution<> spike(0.5, 1.0);
                        payload += spike(gen);
                        log_event({{"event", "environmental_spike_injected"}, {"temp", frame.temperature_c}, {"payload", payload}});
                    }
                }
                frame.payload_value = payload;
                frame.signal_strength_db = -40.0 + noise_dist(gen)*5; // Random RSSI
                
                std::string msg = frame.to_json_string();
                
                if (failure_profile == "corruption" && dis(gen) < 0.02) {
                    // Inject bit flip
                    msg[msg.size() / 2] ^= 0x01; // flip one bit in the middle of JSON
                    log_event({{"event", "packet_corrupted"}, {"seq", frame.seq}});
                }
                
                sock.send_to(udp_target_ip, udp_target_port, msg);
            }
            next_frame_time += frame_interval_ns;
            // Catch up if falling behind
            if (next_frame_time < now) next_frame_time = now + frame_interval_ns;
        }
        
        if (now >= next_hb_time) {
            common::Heartbeat hb;
            hb.node_id = node_id;
            hb.seq = ++seq_hb;
            hb.node_time_ns = get_node_time(now);
            
            std::string msg = hb.to_json_string();
            // Heartbeats could also be corrupted if strictly applying to "per packet"
            if (failure_profile == "corruption" && dis(gen) < 0.02) {
                msg[msg.size() / 2] ^= 0x01;
                log_event({{"event", "hb_corrupted"}, {"seq", hb.seq}});
            }
            
            sock.send_to(udp_target_ip, udp_target_port, msg);
            
            next_hb_time += hb_interval_ns;
            if (next_hb_time < now) next_hb_time = now + hb_interval_ns;
        }
        
        // Sleep until next event
        uint64_t latest_now = current_time_ns();
        uint64_t next_event = std::min(next_frame_time, next_hb_time);
        if (next_event > latest_now) {
            auto sleep_ns = next_event - latest_now;
            std::this_thread::sleep_for(std::chrono::nanoseconds(sleep_ns));
        }
    }
    
    return 0;
}
