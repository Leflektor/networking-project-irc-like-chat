#pragma once

#include <winsock2.h>
#include <ws2tcpip.h>

#include <string>
#include <sstream>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>

enum class NetResult {
    Ok,
    Disconnected,   // Other side clodes the socket
    SocketError,    // Error in recv/send
    InvalidData,    // Wrong format / size
    Timeout         // For future use
};

NetResult recvAll(SOCKET sock, char* buffer, int totalBytes);
NetResult recvPacket(SOCKET sock, std::string& outData);
NetResult sendAll(SOCKET sock, const char* buffer, int totalBytes);
NetResult sendPacket(SOCKET sock, const std::string& data);

// helpers
std::string trim(const std::string& s);
const char* toString(NetResult r);
