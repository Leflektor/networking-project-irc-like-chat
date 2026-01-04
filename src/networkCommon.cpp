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
            return false; // rozłączenie lub błąd
        }

        received += result;
    }

    return true;
}

bool recvPacket(SOCKET sock, std::string& outData)
{
    uint32_t netLength;

    // 1️⃣ odbierz długość
    if (!recvAll(sock, (char*)&netLength, sizeof(netLength))) // sizeof(netLength) = 4 bajty - pobieramy pierwsze 4 bajty,
        return false;                                         // ktore beda mowic o wielkosci pozniejszej wiadomosci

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

    // 1️⃣ wyślij długość
    int sent = send(sock, (char*)&netLength, sizeof(netLength), 0);
    if (sent != sizeof(netLength))
        return false;

    // 2️⃣ wyślij dane
    sent = send(sock, data.data(), length, 0);
    if (sent != length)
        return false;

    return true;
}

