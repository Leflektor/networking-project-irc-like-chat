#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include "NetworkClient.h"
#include "NetworkCommon.h"
#include <iostream>

bool NetworkClient::connectToServer(const std::string& ip, int port)
{
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
        return false;

    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET)
        return false;

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(port);

    if (inet_pton(AF_INET, ip.c_str(), &server.sin_addr) != 1) {
        closesocket(sock);
        return false;
    }

    if (connect(sock, (sockaddr*)&server, sizeof(server)) == SOCKET_ERROR) {
        closesocket(sock);
        return false;
    }

    socketHandle = sock;      // <-- BEZ rzutowania
    connected = true;
    return true;
}


void NetworkClient::start(const std::string& ip, int port)
{
    if (!connectToServer(ip, port)) {
        std::cout << "Client failed to connect\n";
        return;
    }

    std::cout << "Client connected\n";

    std::string nick;
    std::cout << "Enter nickname: ";
    std::getline(std::cin, nick);

    sendMessage("JOIN|" + nick);

    while (true) {
        std::string msg;
        std::cout << "> ";
        std::getline(std::cin, msg);

        if (msg == "/quit")
            break;

        if (!msg.empty())
            sendMessage("MSG|" + msg);
    }
}



void NetworkClient::sendMessage(const std::string& msg){
    if (!connected)
        return;

    SOCKET sock = (SOCKET)socketHandle;


    if (!sendPacket(sock, msg)) {
        connected = false;
    }
}

std::string NetworkClient::receiveMessage()
{
    if (!connected)
        return "";

    SOCKET sock = (SOCKET)socketHandle;

    std::string msg;
    if (!recvPacket(sock, msg)) {
        connected = false;
        return "";
    }
    
    return msg;
}
