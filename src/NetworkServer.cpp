#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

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
    printLocalIPs();

    while (true) {
        SOCKET clientSock = accept(listenSock, nullptr, nullptr);
        if (clientSock == INVALID_SOCKET)
            continue;

        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clients.push_back({ clientSock, "" }); // No nickname yet, will set after JOIN msg
            std::cout << "Client connected (" << clientSock << ") | total: " << clients.size() << " | Nicknamed: " << countNicknamedClientsNoLock() << "\n";
        }

        std::thread(&NetworkServer::handleClient, this, clientSock).detach();
    }    
}

void NetworkServer::handleClient(SOCKET clientSock)
{
    std::string msg;

    bool isNicknamed = false;

    while(!isNicknamed) // 0) Setting clients nickname, if he sends one that isn't taken server responds with SYS|OK msg, 
                        // if taken server responds with SYS|TAKEN
    {
        // 1) If connection broke or error occured socket disconnects and client is removed from the vector
        if (!recvPacket(clientSock, msg)) 
        {
            closesocket(clientSock);
            removeClient(clientSock);
            return;
        }
        
        // 2) If the message isn't divided into message type info first and second into message data then socket gets disconnected and removed from the vector of connected clients
        auto pos = msg.find('|');
        if (pos == std::string::npos) 
        {
            closesocket(clientSock);
            removeClient(clientSock);
            return;
        }
    
        // 3) Dividing message into type and data parts
        std::string type = msg.substr(0, pos);
        std::string data = msg.substr(pos + 1);
        
        // 4) JOIN message must be first and it sets clients nickname, if not JOIN then disconnects
        if (type != "JOIN" || data.empty()) 
        {
            closesocket(clientSock);
            removeClient(clientSock);
            return;
        }
        
        // 5) Checking if nick isn't taken on locked resources by mutex and if so, then setting clients nickname, if not then sending SYS|TAKEN msg
        {
            std::cout << "Nickname send: " << data << "\n";
            std::lock_guard<std::mutex> lock(clientsMutex);
            if(findClientbyNickNoLock(data))
            {
                sendPacket(clientSock, "SYS|TAKEN");
                std::cout << "This nick is already taken: " << data << "\n";
            }
            else
            {
                auto* me = findClientbySockNoLock(clientSock);
                if (me) me->nick = data;
                
                std::cout << "Client (" << clientSock <<") set nickname to: " << data << " | total: " << clients.size() << " | Nicknamed: " << countNicknamedClientsNoLock() << "\n";
                sendPacket(clientSock, "SYS|OK");
                isNicknamed = true;
                sendPacket(clientSock, "SYS|You have joined the chat succesfully.");
                std::cout << "Nickname: " << data << " set succesfully\n";
            }
        }
        if(isNicknamed)
        {
            broadcastSys(clientSock, data + " joined the chat");
        }
    }
    
    // 6) Message loop, ends if client disconnects itself
    while (recvPacket(clientSock, msg)) {
        auto p = msg.find('|');
        if (p == std::string::npos)
        {
            std::cout << "No divider found in the message!\n";
            continue;
        } 
        
        std::string type = msg.substr(0, p);
        std::string payload = msg.substr(p + 1);

        if (payload.empty()) 
        {
            std::cout << "Payload of the message is empty!\n";
            continue;
        }

        // MSG message format: MSG|Message
        if (type == "MSG") {
            broadcastMsg(clientSock, payload);
        }
        // PRIV message format: PRIV|NICKNAME|Message
        else if(type == "PRIV"){
            auto p2 = payload.find('|');
            std::string recipientNickname = payload.substr(0, p2);
            std::string message = payload.substr(p2 + 1);
            sendPriv(clientSock, recipientNickname, message);
        }
        // LIST message format: LIST|number of anserwes wanted(up to 100, default/least 10, if sent 0-9 then sets to 10)
        else if(type == "LIST"){
            int amount = 0;
            try{
                size_t pos;
                std::string trimmedPayload = trim(payload);
                amount = std::stoi(trimmedPayload, &pos);
                if(pos != trimmedPayload.size())  throw std::invalid_argument("extra chars");
                if(amount < 10 || amount > 100) throw std::out_of_range("range");
                sendList(clientSock, amount);
            }
            catch(const std::out_of_range& e)
            {
                std::cout << "Error type: " << e.what() << "\n";
            }
            catch(const std::invalid_argument& e)
            {
                std::cout << "Error type: " << e.what() << "\n";
            }
            catch(const std::exception& e)
            {
                std::cout << "Unknown error: " << e.what() << "\n";
            }
        }
        // NICK message format: NICK|new nickname
        else if(type == "NICK"){
            std::string outToAll;
            std::string out;
            {
                std::lock_guard<std::mutex> lock(clientsMutex);
                auto* me = findClientbySockNoLock(clientSock);
                if (me){
                    if (!me->nick.empty()){
                        
                        std::cout << "New nick: " << payload << " current nick: " << me->nick << "\n"; // delete later
                        
                        if (me->nick == payload) // Check if current nickname and new one are the same. 
                        {
                            std::string out = "SYS|That is already your current nickname.";
                            sendPacket(clientSock, out);
                            continue;
                        }
                        if(findClientbyNickNoLock(payload)) // If current and new nicknames are diffrent check if new one isn't taken by someone else
                        {
                            std::string out = "SYS|This nickname is already taken, try diffrent one.";
                            sendPacket(clientSock, out);
                            continue;
                        }
                        outToAll = "User: " + me->nick + " has changed his nick to: " + payload;
                        out = "SYS|Your old nickname: " + me->nick + " has been changed to: " + payload; 
                        sendPacket(clientSock, out);
                        me->nick = payload;
                    }
                    else // Sender has no nickname
                    {
                        continue;
                    }
                }
                else // Somehow no socket of sender in vector of clients
                {
                    continue;
                }  
            }
            broadcastSys(clientSock, outToAll);
        }
        // UNKNOWN packet type
        else {
            std::cout << "Unknown packet type: " << type << "\n"; 
        }
    }

    // 7) After client disconnects, it's socket gets closed and removed from clientInfo vector and it's nickname is sent to all remaining clients
    std::string leftNick;
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* me = findClientbySockNoLock(clientSock);
        if (me) leftNick = me->nick;
    }

    if (!leftNick.empty())
    {
        broadcastSys(clientSock, leftNick + " left the chat");
    }

    closesocket(clientSock);
    removeClient(clientSock);

    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        std::cout << "Client (" << clientSock <<") with nickname: " << leftNick << " left the chat. | total: " << clients.size() << " | Nicknamed: " << countNicknamedClientsNoLock() << "\n";
    }
}


// Broadcasts
void NetworkServer::broadcastMsg(SOCKET clientSock, const std::string& msg)
{
    std::string senderNick;

    // If there is no clientInfo about the sender, or it's missing nickname then server ignores such message
    {
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* clientInfo = findClientbySockNoLock(clientSock);
        if (!clientInfo || clientInfo->nick.empty()) return;
        senderNick = clientInfo->nick;
    }

    // Logging to server console (can delete later)
    std::cout << senderNick + ": MSG|" + msg << "\n";

    // Message which server will broadcast to all the clients but the sender
    // Format of the broadcasted message: MSG|NICKNAME|Message
    std::string out = "MSG|" + senderNick + "|" + msg;

    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto& c : clients) {
        if (c.sock != clientSock && !c.nick.empty()) {
            sendPacket(c.sock, out);
        }
    }
}

void NetworkServer::broadcastSys(SOCKET clientSock, const std::string& msg)
{
    std::lock_guard<std::mutex> lock(clientsMutex);
    for (auto& c : clients) {
        if(c.sock != clientSock && !c.nick.empty())
        {
            sendPacket(c.sock, "SYS|" + msg);
        }
    }
}

void NetworkServer::sendPriv(SOCKET clientSock, const std::string& recipientNickname, const std::string& msg)
{   
    std::string senderNick;
    {
        // If there is no clientInfo about the sender, or it's missing nickname then server ignores such message
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* clientInfo = findClientbySockNoLock(clientSock);
        if (!clientInfo || clientInfo->nick.empty()) return;
        senderNick = clientInfo->nick;
    }

    SOCKET recipientSock;
    {
        // If there is no recipient connected, then there is noSuchUserMSg sent to sender
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* recipientInfo = findClientbyNickNoLock(recipientNickname);
        if (!recipientInfo){
            std::string noSuchUserMsg= "There is no user with nickname: \"" + recipientNickname + "\" connected right now.";
            sendPacket(clientSock, "SYS|" + noSuchUserMsg);
            return;
        }
        recipientSock = recipientInfo->sock;
    }

    // Format of the PRIV message from server: PRIV|SENDERNICK|MESSAGE
    std::string privMessage = "PRIV|" + senderNick + "|" + msg;

    sendPacket(recipientSock, privMessage);
}

void NetworkServer::sendList(SOCKET clientSock, int amount)
{
    std::string clientNick;
    std::string listOfUsers;
    {
        // If there is no clientInfo about the sender, or it's missing nickname then server ignores such message
        std::lock_guard<std::mutex> lock(clientsMutex);
        auto* clientInfo = findClientbySockNoLock(clientSock);
        if (!clientInfo || clientInfo->nick.empty()) return;
        clientNick = clientInfo->nick;

        int counter = 0;
        for (auto &client : clients)
        {
            if(counter >= amount) break;

            if(client.nick.empty()) continue;
            if(client.nick == clientNick) continue;
            listOfUsers += client.nick + ",";
            counter++;
        }
    }
    if(listOfUsers.empty())
    {
        // std::cout << "LIST|" + listOfUsers + "\n";
        sendPacket(clientSock, "SYS|You are the only connected user right now.");
        return;
    }

    listOfUsers.pop_back();
    // std::cout << "LIST|" + listOfUsers + "\n";
    sendPacket(clientSock, "LIST|" + listOfUsers);
}

// Helpers
ClientInfo* NetworkServer::findClientbySockNoLock(SOCKET sock)
{
    for (auto& c : clients) {
        if (c.sock == sock)
            return &c;
    }
    return nullptr;
}

ClientInfo* NetworkServer::findClientbyNickNoLock(const std::string& nickname)
{
    for (auto& c : clients) {
        if (c.nick == nickname)
        return &c;
    }
    return nullptr;
}

void NetworkServer::removeClient(SOCKET sock)
{
    std::lock_guard<std::mutex> lock(clientsMutex);
    clients.erase(
        std::remove_if(clients.begin(), clients.end(),
            [&](const ClientInfo& c){ return c.sock == sock; }),
        clients.end()
    );
}

int NetworkServer::countNicknamedClientsNoLock()
{
    int count = 0;
    for (auto& client : clients){
        if (!client.nick.empty())
        count++;
    }
    return count;
}

void NetworkServer::printLocalIPs()
{
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) == SOCKET_ERROR)
        return;

    addrinfo hints{}, *res;
    hints.ai_family = AF_INET;

    if (getaddrinfo(hostname, nullptr, &hints, &res) != 0)
        return;

    std::cout << "Server available at:\n";

    for (addrinfo* p = res; p != nullptr; p = p->ai_next)
    {
        sockaddr_in* addr = (sockaddr_in*)p->ai_addr;
        std::cout << "  - " << inet_ntoa(addr->sin_addr) << "\n";
    }

    freeaddrinfo(res);
}
