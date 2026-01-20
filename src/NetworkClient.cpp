#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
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
    if (!connectToServer(ip, port)) {
        std::cout << "Client failed to connect\n";
        getchar();
        return;
    }

    running = true;

    std::cout << "Client connected\n";

    {
        std::string nick;   
        while(!isNicknamed)
        {
            std::cout << "Enter nickname: ";
            std::getline(std::cin, nick);
            sendMessage("JOIN|" + nick);
            std::string packet = receiveMessage();
            if(packet == "SYS|OK")
            {
                std::cout << "Your nickname has been succesfully set on the server!\n";
                isNicknamed = true;
            }
            else if(packet == "SYS|TAKEN")
            {
                std::cout << "This nickname is already taken, try diffrent one.\n";
            }
            else
            {
                std::cout << "Error has occured.\n" << "Packet: " << packet << "\n";
            }
        }
    }
    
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
        {
            // Message parser so system know what type of message is being sent
            // Format of  MSG: message
            // Format of PRIV: /priv "NICKNAME" message
            // Format of LIST: /list NUMBER(up to 100, if below 10 defaults to 10) or no argument which also deafults to 10
            // Format of NICK: /nick NEWNICKNAME
            if(line[0] =='/') // If true then string started with '/' so it started like command
            {
                std::string command;
                std::string payload;


                auto p = line.find(' '); 
                if (line == "/list")
                {
                    command = line;
                    payload = "";
                }
                else if (p == std::string::npos) // Checking if there is second argument after the command
                {
                    std::lock_guard<std::mutex> lock(coutMutex);
                    std::cout << "You have used non existent command or didn't provide second argument to correct command!\n";
                    continue; // If there isn't skip this iteration
                }
                else
                {                    
                    command = line.substr(0, p);
                    payload = line.substr(p + 1);
                }

                if(command == "/priv")
                {
                    if (payload[0] = '"')
                    {
                        auto p2 = payload.find("\" ", 1);
                        std::string recipientNick = payload.substr(1, p2 - 1);
                        std::string message = payload.substr(p2 + 2);                        
                        std::string out = "PRIV|" + recipientNick + "|" + message;
                        sendMessage(out);
                    }
                    else
                    {
                        std::lock_guard<std::mutex> lock(coutMutex);
                        std::cout << "Wrong format of priv command, correct format is: /priv \"nickname\" message\n";
                    }
                }
                else if(command == "/list")
                {
                    std::lock_guard<std::mutex> lock(coutMutex);
                    try{
                        if(payload.empty()) payload = "10"; // If ther's no second argument then deafulting to 10

                        size_t pos;
                        std::string trimmedPayload = trim(payload);
                        int amount = std::stoi(trimmedPayload, &pos);             

                        if(pos != trimmedPayload.size())  throw std::invalid_argument("extra chars");
                        if(amount < 0 || amount > 100) throw std::out_of_range("range");
                        if(amount < 10) trimmedPayload = "10"; // Defaulting to 10 if less then 10
                        
                        std::string out = "LIST|" + trimmedPayload;
                        sendMessage(out);
                    }
                    catch(const std::out_of_range& e)
                    {
                        std::cout << "[ERROR] type: " << e.what() << " - Argument to /list should be only a number beetwen 10-100.\n";
                    }
                    catch(const std::invalid_argument& e)
                    {
                        std::cout << "[ERROR] type: " << e.what() << " - Argument to /list should be only a number beetwen 10-100.\n";
                    }
                    catch(const std::exception& e)
                    {
                        std::cout << "[Unknow ERROR] type: " << e.what() << "\n";
                    }
                }
                else if(command == "/nick")
                {
                    std::string out = "NICK|" + payload;
                    sendMessage(out);
                }
            }
            else
            {
                sendMessage("MSG|" + line);
            }
        }
    }

    running = false;

    if(receiverThread.joinable()){
        receiverThread.join();
        exit(0);
    }
}

// 

std::string NetworkClient::receiveMessage()
{
    if (!connected) return "";

    std::string msg;
    if (!recvPacket(socketHandle, msg)) {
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
        printPacket(packet, coutMutex);
    }
}

void NetworkClient::sendMessage(const std::string& msg){
    if (!connected) return;

    if (!sendPacket(socketHandle, msg)) {
        connected = false;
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