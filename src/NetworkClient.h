#pragma once
#include <winsock2.h>

#include <string>
#include <thread>
#include <mutex>
#include <algorithm>
#include <atomic>

class NetworkClient {
public:
    bool connectToServer(const std::string& ip, int port);
    void start(const std::string& ip, int port);

    void sendMessage(const std::string& msg);
    std::string receiveMessage();
    
private:
    SOCKET socketHandle = INVALID_SOCKET;
    bool connected = false;

    std::atomic<bool> running{false};
    std::thread receiverThread;
    std::mutex coutMutex;

    void receiverLoop();
    void printPacket(const std::string& packet, std::mutex& coutMutex);
};
