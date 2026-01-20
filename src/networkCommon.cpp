#include <winsock2.h>
#include "NetworkCommon.h"
#include <ws2tcpip.h>
#include <string>

bool recvAll(SOCKET sock, char* buffer, int totalBytes)
{
    int received = 0;

    while (received < totalBytes) {
        int result = recv(
            sock,
            buffer + received,
            totalBytes - received,
            0
        );

        if (result <= 0) {
            return false; // Sender disconeccted or error occured
        }

        received += result;
    }

    return true;
}

bool recvPacket(SOCKET sock, std::string& outData)
{
    uint32_t netLength;

    // 1️⃣ odbierz długość
    if (!recvAll(sock, (char*)&netLength, sizeof(netLength))) // sizeof(netLength) = 4 bytes - draws first 4 bytes,
        return false;                                         // which will specify size of the incoming message

    uint32_t length = ntohl(netLength);

    if (length == 0 || length > 65536)
        return false; // sanity check

    outData.resize(length);

    // 2️⃣ odbierz payload
    return recvAll(sock, outData.data(), length);
}

bool sendPacket(SOCKET sock, const std::string& data)
{
    uint32_t length = (uint32_t)data.size();
    uint32_t netLength = htonl(length);

    // 1) Send length
    int sent = send(sock, (char*)&netLength, sizeof(netLength), 0);
    if (sent != sizeof(netLength))
        return false;

    // 2) Send data
    sent = send(sock, data.data(), length, 0);
    if (sent != length)
        return false;

    return true;
}

std::string trim(const std::string& s)
{
    const char* whitespace = " \t\n\r\f\v";

    size_t start = s.find_first_not_of(whitespace);
    if (start == std::string::npos)
        return "";  // string contains only whitespace chars;

    size_t end = s.find_last_not_of(whitespace);
    return s.substr(start, end - start + 1);
}
