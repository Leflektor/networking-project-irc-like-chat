#include <SFML/Graphics.hpp>
#include <iostream>
#include <string>
#include <limits>
#include "NetworkClient.h"
#include "NetworkServer.h"

int main()
{
    bool runAsServer;

    std::cout << "Podaj '0' client, '1' server: ";
    std::cin >> runAsServer;
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    if (runAsServer) {
        NetworkServer server;
        server.start(54000);
    } else {
        NetworkClient client;
        client.start("127.0.0.1", 54000);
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
