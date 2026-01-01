#pragma once

#include <string>
#include <cstdint>
#include <stdexcept>
#include <nlohmann/json.hpp>
#include "common/crc32.hpp"

namespace common {

using json = nlohmann::json;

struct SensorFrame {
    std::string msg_type = "sensor_frame";
    uint32_t node_id = 0;
    uint32_t seq = 0;
    uint64_t node_time_ns = 0;
    double payload_value = 0.0;
    double signal_strength_db = 0.0;
    double temperature_c = 0.0;
    uint32_t crc32 = 0;

    std::string to_json_string() const {
        json j = {
            {"msg_type", msg_type},
            {"node_id", node_id},
            {"seq", seq},
            {"node_time_ns", node_time_ns},
            {"payload_value", payload_value},
            {"signal_strength_db", signal_strength_db},
            {"temperature_c", temperature_c}
        };
        std::string payload = j.dump();
        uint32_t calculated_crc = calculate_crc32(payload);
        j["crc32"] = calculated_crc;
        return j.dump();
    }
    
    // Convert string with injected CRC error
    std::string to_json_string_with_crc(uint32_t injected_crc) const {
        json j = {
            {"msg_type", msg_type},
            {"node_id", node_id},
            {"seq", seq},
            {"node_time_ns", node_time_ns},
            {"payload_value", payload_value},
            {"signal_strength_db", signal_strength_db},
            {"temperature_c", temperature_c}
        };
        j["crc32"] = injected_crc;
        return j.dump();
    }

    static SensorFrame from_json(const json& j) {
        SensorFrame frame;
        frame.msg_type = j.at("msg_type").get<std::string>();
        frame.node_id = j.at("node_id").get<uint32_t>();
        frame.seq = j.at("seq").get<uint32_t>();
        frame.node_time_ns = j.at("node_time_ns").get<uint64_t>();
        frame.payload_value = j.at("payload_value").get<double>();
        frame.signal_strength_db = j.at("signal_strength_db").get<double>();
        frame.temperature_c = j.at("temperature_c").get<double>();
        frame.crc32 = j.at("crc32").get<uint32_t>();
        return frame;
    }
};

struct Heartbeat {
    std::string msg_type = "heartbeat";
    uint32_t node_id = 0;
    uint32_t seq = 0;
    uint64_t node_time_ns = 0;
    std::string status = "OK";
    uint32_t crc32 = 0;

    std::string to_json_string() const {
        json j = {
            {"msg_type", msg_type},
            {"node_id", node_id},
            {"seq", seq},
            {"node_time_ns", node_time_ns},
            {"status", status}
        };
        std::string payload = j.dump();
        uint32_t calculated_crc = calculate_crc32(payload);
        j["crc32"] = calculated_crc;
        return j.dump();
    }
    
    std::string to_json_string_with_crc(uint32_t injected_crc) const {
        json j = {
            {"msg_type", msg_type},
            {"node_id", node_id},
            {"seq", seq},
            {"node_time_ns", node_time_ns},
            {"status", status}
        };
        j["crc32"] = injected_crc;
        return j.dump();
    }

    static Heartbeat from_json(const json& j) {
        Heartbeat hb;
        hb.msg_type = j.at("msg_type").get<std::string>();
        hb.node_id = j.at("node_id").get<uint32_t>();
        hb.seq = j.at("seq").get<uint32_t>();
        hb.node_time_ns = j.at("node_time_ns").get<uint64_t>();
        hb.status = j.at("status").get<std::string>();
        hb.crc32 = j.at("crc32").get<uint32_t>();
        return hb;
    }
};

// Validate CRC against the JSON without the crc32 field
inline bool validate_crc32(const json& j) {
    if (!j.contains("crc32")) return false;
    uint32_t received_crc = j["crc32"];
    
    json payload_j = j;
    payload_j.erase("crc32");
    
    // Important: we need the dump to be identical to what was hashed.
    // Fortunately nlohmann::json.dump() is deterministic enough if we order the keys consistently or just dump from the exact same struct generation.
    // Wait: nlohmann json dump order might differ from input string.
    // We should parse, remove CRC, dump, and string compare? No, because float parsing might change formatting.
    // Actually, `from_json` then `to_json` might lose float precision.
    // To be perfectly robust for CRC, the sender computes CRC on its exact dumped JSON dict,
    // and the receiver receives the string, parses it. But we must validate the CRC.
    // The requirement says: "CRC32 is computed over the JSON payload excluding the crc field."
    // Let's re-dump the payload without the crc field. To ensure consistency, we should construct a clean JSON object for verification.
    
    // We will do:
    json verify_j;
    if (j["msg_type"] == "sensor_frame") {
        SensorFrame f = SensorFrame::from_json(j);
        verify_j = {
            {"msg_type", f.msg_type},
            {"node_id", f.node_id},
            {"seq", f.seq},
            {"node_time_ns", f.node_time_ns},
            {"payload_value", f.payload_value},
            {"signal_strength_db", f.signal_strength_db},
            {"temperature_c", f.temperature_c}
        };
    } else if (j["msg_type"] == "heartbeat") {
        Heartbeat f = Heartbeat::from_json(j);
        verify_j = {
            {"msg_type", f.msg_type},
            {"node_id", f.node_id},
            {"seq", f.seq},
            {"node_time_ns", f.node_time_ns},
            {"status", f.status}
        };
    } else {
        return false;
    }
    
    uint32_t calculated = calculate_crc32(verify_j.dump());
    return calculated == received_crc;
}

} // namespace common
