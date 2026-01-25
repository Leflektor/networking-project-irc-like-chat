#pragma once
#include "NetworkCommon.h"
#include <algorithm>


class NetworkClient {
public:
    void start(const std::string& ip, int port);
    void disconnect();
    
private:
    // networking 
    SOCKET socketHandle = INVALID_SOCKET;
    std::atomic<bool> connected{false};
    std::atomic<bool> isNicknamed{false};
    std::atomic<bool> running{false};
    
    // threads
    std::thread receiverThread;

    // helpers
    bool connectToServer(const std::string& ip, int port);
    void receiverLoop();
    void sendMessage(const std::string& msg);
    void onDisconnect(NetResult reason);
    
    // printing/parsing
    void printPacket(const std::string& packet);
    void printMSG(const std::string& payload);
    void printSYS(const std::string& payload);
    void printPRIV(const std::string& payload);
    void printLIST(const std::string& payload);
    std::vector<std::string> split(const std::string& s, char delimiter);

    // sync
    std::mutex coutMutex;
};

