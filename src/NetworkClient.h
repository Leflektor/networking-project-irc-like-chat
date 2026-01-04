#pragma once
#include <winsock2.h>
#include <string>


class NetworkClient {
public:
    bool connectToServer(const std::string& ip, int port);
    void start(const std::string& ip, int port);

    void sendMessage(const std::string& msg);
    std::string receiveMessage();

private:
    SOCKET socketHandle = INVALID_SOCKET;
    bool connected = false;
};
