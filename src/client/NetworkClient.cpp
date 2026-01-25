#include <iostream>
#include "NetworkClient.h"
#include "NetworkCommon.h"

// Initilization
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
    // 1️⃣ CONNECT
    if (!connectToServer(ip, port)) {
        std::cout << "[SYSTEM] Client failed to connect\n";
        return;
    }

    running = true;
    connected = true;

    std::cout << "[SYSTEM] Client connected\n";

    // 2️⃣ HANDSHAKE: NICK
    {
        std::string nick;

        while (running && !isNicknamed) {
            std::cout << "Enter nickname: ";
            std::getline(std::cin, nick);

            if (nick.empty())
                continue;

            // wysyłamy JOIN
            NetResult sr = sendPacket(socketHandle, "JOIN|" + nick);
            if (sr != NetResult::Ok) {
                onDisconnect(sr);
                disconnect();
                return;
            }

            // odbieramy odpowiedź
            std::string packet;
            NetResult rr = recvPacket(socketHandle, packet);
            if (rr != NetResult::Ok) {
                onDisconnect(rr);
                disconnect();
                return;
            }

            if (packet == "SYS|OK") {
                std::cout << "[SYSTEM] Nickname accepted\n";
                isNicknamed = true;
            }
            else if (packet == "SYS|TAKEN") {
                std::cout << "[SYSTEM] Nickname already taken, try again\n";
            }
            else {
                std::cout << "[SYSTEM] Unexpected packet: " << packet << "\n";
            }
        }
    }

    // 3️⃣ START RECEIVER THREAD
    receiverThread = std::thread(&NetworkClient::receiverLoop, this);

    // 4️⃣ MAIN INPUT LOOP
    while (running) {
        std::string line;

        {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "> " << std::flush;
        }

        if (!std::getline(std::cin, line))
            break;

        if (line == "/quit") {
            disconnect();
            return;
        }

        if (line.empty())
            continue;

        // ===== COMMAND PARSING =====
        if (line[0] == '/') {
            std::string command;
            std::string payload;

            auto p = line.find(' ');
            if (p == std::string::npos) {
                command = line;
                payload = "";
            } else {
                command = line.substr(0, p);
                payload = line.substr(p + 1);
            }

            if (command == "/list") {
                if (payload.empty())
                    payload = "10";

                try {
                    std::string trimmed = trim(payload);
                    size_t pos;
                    int amount = std::stoi(trimmed, &pos);

                    if (pos != trimmed.size())
                        throw std::invalid_argument("extra chars");
                    if (amount < 10 || amount > 100)
                        throw std::out_of_range("range");

                    NetResult r = sendPacket(socketHandle, "LIST|" + trimmed);
                    if (r != NetResult::Ok) {
                        onDisconnect(r);
                        break;
                    }
                }
                catch (...) {
                    std::cout << "[SYSTEM] Usage: /list [10-100]\n";
                }
            }
            else if (command == "/priv") {
                if (!payload.empty() && payload[0] == '"') {
                    auto p2 = payload.find("\" ", 1);
                    if (p2 != std::string::npos) {
                        std::string nick = payload.substr(1, p2 - 1);
                        std::string msg = payload.substr(p2 + 2);

                        NetResult r = sendPacket(
                            socketHandle,
                            "PRIV|" + nick + "|" + msg
                        );
                        if (r != NetResult::Ok) {
                            onDisconnect(r);
                            break;
                        }
                    }
                } else {
                    std::cout << "[SYSTEM] Usage: /priv \"nick\" message\n";
                }
            }
            else if (command == "/nick") {
                if (!payload.empty()) {
                    NetResult r = sendPacket(socketHandle, "NICK|" + payload);
                    if (r != NetResult::Ok) {
                        onDisconnect(r);
                        break;
                    }
                }
            }
            else {
                std::cout << "[SYSTEM] Unknown command\n";
            }
        }
        // ===== NORMAL MESSAGE =====
        else {
            NetResult r = sendPacket(socketHandle, "MSG|" + line);
            if (r != NetResult::Ok) {
                onDisconnect(r);
                break;
            }
        }
    }

    // 5️⃣ CLEAN SHUTDOWN
    running = false;

    if (receiverThread.joinable())
        receiverThread.join();

    disconnect();
}

void NetworkClient::receiverLoop()
{
    while (running) {
        std::string packet;
        NetResult r = recvPacket(socketHandle, packet);

        if (r != NetResult::Ok) {
            onDisconnect(r);
            return;
        }

        printPacket(packet);
    }
}

void NetworkClient::sendMessage(const std::string& msg)
{
    if (!connected) return;

    NetResult res = sendPacket(socketHandle, msg);
    if (res != NetResult::Ok) {
        connected = false;
        running = false;
        onDisconnect(res);
    }
}

void NetworkClient::printPacket(const std::string& packet)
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
        printSYS(rest);
    }
    else if (type == "MSG") {
        printMSG(rest);
    }
    else if (type == "PRIV"){
        printPRIV(rest);
    }
    else if (type == "LIST"){
        printLIST(rest);
    }
    else {
        std::cout << "UNKNOWN TYPE OF PACKET: " << packet << "\n";
    }
}

void NetworkClient::printMSG(const std::string& payload)
{
    auto p = payload.find('|');
    if (p != std::string::npos) {
        std::string nick = payload.substr(0, p);
        std::string text = payload.substr(p + 1);
        std::cout << "\r" << nick << ": " << text << "\n> ";
    }
}

void NetworkClient::printSYS(const std::string& payload)
{
    std::cout << "\r[SYSTEM] " << payload << "\n> ";
}

void NetworkClient::printPRIV(const std::string& payload)
{
    // Format of received payload: SENDERNICK|MESSAGE
    auto p = payload.find('|');
    if (p != std::string::npos) {
        std::string nick = payload.substr(0, p);
        std::string text = payload.substr(p + 1);
        std::cout << "\r[PRIV] " << nick << ": " << text << "\n> ";
    }
}

void NetworkClient::printLIST(const std::string& payload)
{
    std::cout << "\r[SYSTEM] currently connected users: " << "\n";

    int counter = 0;
    int lineCounter = 0;
    
    for (const auto& user : split(payload, ','))
    {
        counter++;
        lineCounter++;

        std::cout << counter << ". " << user << "  ";
        if (lineCounter % 3 == 0) std::cout << "\n";
    }
    if(lineCounter % 3 != 0)std::cout << "\n";
    std::cout << "> ";
}

void NetworkClient::onDisconnect(NetResult reason)
{    
    if (!running) return;

    std::lock_guard<std::mutex> lock(coutMutex);
    std::cout << "\n[SYSTEM] Disconnected: "
              << toString(reason) << "\n";

    disconnect();
}

void NetworkClient::disconnect()
{
    running = false;
    connected = false;

    if (socketHandle != INVALID_SOCKET) {
        shutdown(socketHandle, SD_BOTH);
        closesocket(socketHandle);
        socketHandle = INVALID_SOCKET;
    }

    if (receiverThread.joinable()) {
        receiverThread.join();   // 🔑 KLUCZ
    }

    WSACleanup();
}

std::vector<std::string> NetworkClient::split(const std::string& s, char delimiter)
{
    std::vector<std::string> result;
    std::stringstream ss(s);
    std::string item;

    while (std::getline(ss, item, delimiter))
    {
        if (!item.empty())
            result.push_back(item);
    }

    return result;
}