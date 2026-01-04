#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>

#include <iostream>
#include <algorithm>
#include <thread>

#include "NetworkServer.h"
#include "NetworkCommon.h"

bool NetworkServer::start(int port)
{
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET)
        return false;

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);
    server.sin_addr.s_addr = INADDR_ANY;

    if (bind(listenSock, (sockaddr*)&server, sizeof(server)) == SOCKET_ERROR)
        return false;

    listen(listenSock, SOMAXCONN);
    std::cout << "Server listening on port " << port << "\n";

    while (true) {
        SOCKET clientSock = accept(listenSock, nullptr, nullptr);
        if (clientSock == INVALID_SOCKET)
            continue;

        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clients.push_back({ clientSock, "" }); // No nickname yet, will set after JOIN msg
        }

        std::cout << "Client connected (" << clientSock << ")\n";
        std::thread(&NetworkServer::handleClient, this, clientSock).detach();
    }    
}

void NetworkServer::handleClient(SOCKET clientSock)
{
    std::string msg;

    // 1) JOIN musi być pierwszy
    if (!recvPacket(clientSock, msg)) { // ZAPYTAC CZEMU TO TAK DZIALA
        closesocket(clientSock);
        removeClient(clientSock);
        return;
    }

    auto pos = msg.find('|');
    if (pos == std::string::npos) {
        closesocket(clientSock);
        removeClient(clientSock);
        return;
    }

    std::string type = msg.substr(0, pos);
    std::string data = msg.substr(pos + 1);

    if (type != "JOIN" || data.empty()) {
        closesocket(clientSock);
        removeClient(clientSock);
        return;
    }

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* me = findClientNoLock(clientSock);
        if (me) me->nick = data;
    }

    std::cout << "Client (" << clientSock <<") set nickname to: " << data << "\n";
    broadcastSys(data + " joined the chat");

    // 2) pętla MSG
    while (recvPacket(clientSock, msg)) {
        auto p = msg.find('|');
        if (p == std::string::npos) continue;

        std::string t = msg.substr(0, p);
        std::string payload = msg.substr(p + 1);

        if (t == "MSG") {
            if (!payload.empty())
                broadcastMsg(clientSock, payload);
        }
        // w przyszłości: NICK, LIST, PRIV, itd.
    }

    // 3) rozłączenie
    std::string leftNick;
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* me = findClientNoLock(clientSock);
        if (me) leftNick = me->nick;
    }

    closesocket(clientSock);
    removeClient(clientSock);

    if (!leftNick.empty())
        broadcastSys(leftNick + " left the chat");
}


// Broadcasts
void NetworkServer::broadcastMsg(SOCKET sender, const std::string& text)
{
    std::string senderNick;

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* me = findClientNoLock(sender);
        if (!me || me->nick.empty()) return; // nie ma JOIN -> ignoruj
        senderNick = me->nick;
    }

    std::cout << senderNick + ": MSG|" + text << "\n";

    // wiadomość, którą rozsyłamy
    std::string out = "MSG|" + senderNick + "|" + text;

    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto& c : clients) {
        if (c.sock != sender) {
            sendPacket(c.sock, out);
        }
    }
}

void NetworkServer::broadcastSys(const std::string& msg)
{
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto& c : clients) {
        sendPacket(c.sock, "SYS|" + msg);
    }
}


// Helpers
ClientInfo* NetworkServer::findClientNoLock(SOCKET sock)
{
    for (auto& c : clients) {
        if (c.sock == sock)
            return &c;
    }
    return nullptr;
}

void NetworkServer::removeClient(SOCKET sock)
{
    std::lock_guard<std::mutex> lock(clientsMutex);
    clients.erase(
        std::remove_if(clients.begin(), clients.end(),
            [&](const ClientInfo& c){ return c.sock == sock; }), // ZAPYTAC O TE LINIE
        clients.end()
    );
}