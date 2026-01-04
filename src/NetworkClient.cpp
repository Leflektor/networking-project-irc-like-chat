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

    running = true;

    std::cout << "Client connected\n";

    std::string nick;
    std::cout << "Enter nickname: ";
    std::getline(std::cin, nick);
    sendMessage("JOIN|" + nick);

    // Start receiver Thread

    receiverThread = std::thread(&NetworkClient::receiverLoop, this);

    while (running) {
        std::string line;
        {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "> " << std::flush;
            
        }
        
        if(!std::getline(std::cin, line))
            break;


        if (line == "/quit")
        {
            running = false;
            break;
        }

        if (!line.empty())
            sendMessage("MSG|" + line);
    }

    running = false;

    if(receiverThread.joinable())
        receiverThread.join();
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

void NetworkClient::receiverLoop(){
    while(running){
        std::string packet = receiveMessage();

        if(packet.empty()){
            running = false;
            break;
        }

        {
            // std::lock_guard<std::mutex> lock(coutMutex);
            // std::cout << packet << "\n> ";
            printPacket(packet, coutMutex);

        }

    }
}

void NetworkClient::printPacket(const std::string& packet, std::mutex& coutMutex)
{
    auto p1 = packet.find('|');
    if (p1 == std::string::npos) {
        std::lock_guard<std::mutex> lock(coutMutex);
        std::cout << packet << "\n";
        return;
    }

    std::string type = packet.substr(0, p1);
    std::string rest = packet.substr(p1 + 1);

    std::lock_guard<std::mutex> lock(coutMutex);

    if (type == "SYS") {
        std::cout << "\r[system] " << rest << "\n> ";
    }
    else if (type == "MSG") {
        auto p2 = rest.find('|');
        if (p2 != std::string::npos) {
            std::string nick = rest.substr(0, p2);
            std::string text = rest.substr(p2 + 1);
            std::cout << "\r" << nick << ": " << text << "\n> ";
        }
    }
    else {
        std::cout << packet << "\n";
    }
}
