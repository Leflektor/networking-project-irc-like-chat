#pragma once
#include <winsock2.h>
#include <string>

bool recvAll(SOCKET sock, char* buffer, int totalBytes);

bool recvPacket(SOCKET sock, std::string& outData);

bool sendPacket(SOCKET sock, const std::string& data);

std::string trim(const std::string& s);