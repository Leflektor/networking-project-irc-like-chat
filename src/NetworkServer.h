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

    // Broadcasts / Senders
    void broadcastMsg(SOCKET clientSock, const std::string& msg);
    void broadcastSys(SOCKET clientSock, const std::string& msg);
    void sendPriv(SOCKET clientSock, const std::string& recipientNickname, const std::string& msg);
    void sendList(SOCKET clientSock, int amount);

    // Helpers
    ClientInfo* findClientbySockNoLock(SOCKET sock);
    ClientInfo* findClientbyNickNoLock(const std::string& nickname);
    void removeClient(SOCKET sock);
    int countNicknamedClientsNoLock();
    void printLocalIPs();
};
