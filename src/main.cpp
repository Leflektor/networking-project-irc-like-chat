#include <SFML/Graphics.hpp>
#include <iostream>
#include <string>
#include <limits>
#include "NetworkClient.h"
#include "NetworkServer.h"

int main()
{
    bool runAsServer;

    std::cout << "Podaj '1' server, '0' client: ";
    std::cin >> runAsServer;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    if (runAsServer)
    {
        int port;
        std::cout << "Podaj port: ";
        std::cin >> port;

        NetworkServer server;
        server.start(port);
    }
    else
    {
        std::string ip;
        int port;

        std::cout << "Podaj IP serwera: ";
        std::getline(std::cin, ip);

        std::cout << "Podaj port: ";
        std::cin >> port;
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

        NetworkClient client;
        client.start(ip, port);
    }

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
