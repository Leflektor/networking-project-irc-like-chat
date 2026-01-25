#include <iostream>
#include <string>
#include <limits>
#include "NetworkServer.h"

int main()
{
    int port;
    std::cout << "Enter server listening port: ";
    std::cin >> port;
    NetworkServer server;
    server.start(port);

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
