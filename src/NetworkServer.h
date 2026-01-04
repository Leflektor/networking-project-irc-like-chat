#pragma once
#include <winsock2.h>
#include <string>
#include <vector>
#include <mutex>

struct ClientInfo {
    SOCKET sock;
    std::string nick;
};

class NetworkServer {
public:
    bool start(int port);

private:
    std::vector<ClientInfo> clients;
    std::mutex clientsMutex;

    void handleClient(SOCKET clientSock);

    // Broadcasty
    void broadcastMsg(SOCKET sender, const std::string& text);
    void broadcastSys(const std::string& msg);

    // Helpers
    ClientInfo* findClientNoLock(SOCKET sock);
    void removeClient(SOCKET sock);
};
