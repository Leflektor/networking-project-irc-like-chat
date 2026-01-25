#include "NetworkCommon.h"

// Communication protocol
NetResult recvAll(SOCKET sock, char* buffer, int totalBytes)
{
    int received = 0;

    while (received < totalBytes) {
        int result = recv(
            sock,
            buffer + received,
            totalBytes - received,
            0
        );

        if (result == 0) {
            return NetResult::Disconnected; // Sender disconeccted or error occured
        }
        if (result < 0){
            return NetResult::SocketError;
        }

        received += result;
    }
    return NetResult::Ok;
}

NetResult recvPacket(SOCKET sock, std::string& outData)
{
    uint32_t netLength = 0;

    // 1️⃣ Receive length of message
    // sizeof(netLength) = 4 bytes - draws first 4 bytes, which will specify size of the incoming message
    NetResult r = recvAll(sock, (char*)&netLength, sizeof(netLength));

    if (r != NetResult::Ok)
        return r;

    uint32_t length = ntohl(netLength);

    if (length == 0 || length > 65536)
        return NetResult::InvalidData; // sanity check

    outData.resize(length);

    // 2️⃣ Receive payload
    return recvAll(sock, outData.data(), length);
}

NetResult sendAll(SOCKET sock, const char* buffer, int totalBytes)
{
    int sentTotal = 0;

    while (sentTotal < totalBytes) {
        int sent = send(
            sock,
            buffer + sentTotal,
            totalBytes - sentTotal,
            0
        );

        if (sent == 0)
            return NetResult::Disconnected;

        if (sent < 0)
            return NetResult::SocketError;

        sentTotal += sent;
    }

    return NetResult::Ok;
}

NetResult sendPacket(SOCKET sock, const std::string& data)
{
    uint32_t length = (uint32_t)data.size();
    uint32_t netLength = htonl(length);

    // 1️⃣ send length
    NetResult r = sendAll(sock, (char*)&netLength, sizeof(netLength));
    if (r != NetResult::Ok)
        return r;

    // 2️⃣ send payload
    return sendAll(sock, data.data(), length);
}

// Helpers
std::string trim(const std::string& s)
{
    const char* whitespace = " \t\n\r\f\v";

    size_t start = s.find_first_not_of(whitespace);
    if (start == std::string::npos)
        return "";  // string contains only whitespace chars;

    size_t end = s.find_last_not_of(whitespace);
    return s.substr(start, end - start + 1);
}

const char* toString(NetResult r)
{
    switch (r)
    {
        case NetResult::Ok:           return "Ok";
        case NetResult::Disconnected: return "Disconnected";
        case NetResult::InvalidData:  return "InvalidData";
        case NetResult::SocketError:  return "SocketError";
        case NetResult::Timeout:      return "Timeout";
        default:                      return "Unknown";
    }
}
