#pragma once
#include <string>
#include <stdexcept>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstring>

namespace common {

class UdpSocket {
public:
    UdpSocket() {
        fd_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd_ < 0) {
            throw std::runtime_error("Failed to create UDP socket");
        }
    }
    
    ~UdpSocket() {
        if (fd_ >= 0) close(fd_);
    }
    
    void bind(const std::string& ip, int port) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        if (ip.empty() || ip == "0.0.0.0") {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else {
            inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);
        }
        
        // Allow reuse
        int opt = 1;
        setsockopt(fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        
        if (::bind(fd_, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            throw std::runtime_error("Failed to bind UDP socket to " + ip + ":" + std::to_string(port));
        }
    }
    
    void send_to(const std::string& ip, int port, const std::string& data) {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, ip.c_str(), &addr.sin_addr);
        
        sendto(fd_, data.data(), data.size(), 0, (struct sockaddr*)&addr, sizeof(addr));
    }
    
    std::string receive(int timeout_ms = 0) {
        if (timeout_ms > 0) {
            fd_set readfds;
            FD_ZERO(&readfds);
            FD_SET(fd_, &readfds);
            struct timeval tv;
            tv.tv_sec = timeout_ms / 1000;
            tv.tv_usec = (timeout_ms % 1000) * 1000;
            int ret = select(fd_ + 1, &readfds, NULL, NULL, &tv);
            if (ret <= 0) return "";
        }
        
        char buffer[65536];
        sockaddr_in sender_addr;
        socklen_t sender_len = sizeof(sender_addr);
        
        ssize_t bytes_read = recvfrom(fd_, buffer, sizeof(buffer), 0, (struct sockaddr*)&sender_addr, &sender_len);
        if (bytes_read > 0) {
            return std::string(buffer, bytes_read);
        }
        return "";
    }
    
    void set_non_blocking(bool nb) {
        int flags = fcntl(fd_, F_GETFL, 0);
        if (nb) {
            flags |= O_NONBLOCK;
        } else {
            flags &= ~O_NONBLOCK;
        }
        fcntl(fd_, F_SETFL, flags);
    }

private:
    int fd_ = -1;
};

} // namespace common
