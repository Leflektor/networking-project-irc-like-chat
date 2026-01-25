#include <SFML/Graphics.hpp>
#include <iostream>
#include <limits>
#include "NetworkClient.h"

int main()
{
    std::string ip;
    int port;
    std::cout << "Welcome to simple IRC-like chat app.\n";
    std::cout << "Enter server IP address: ";
    std::getline(std::cin, ip);
    std::cout << "Enter server port: ";
    std::cin >> port;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    NetworkClient client;
    client.start(ip, port);

    // sf::RenderWindow window(sf::VideoMode(800, 600), "SFML test window");

    // while (window.isOpen())
    // {
    //     sf::Event event;
    //     while (window.pollEvent(event))
    //     {
    //         if (event.type == sf::Event::Closed)
    //             window.close();
    //     }

    //     window.clear(sf::Color::Blue);
    //     window.display();
    // }

    return 0;
}
