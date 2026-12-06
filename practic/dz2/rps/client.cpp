// Клиент игры "Камень-ножницы-бумага".
// Порядок работы:
// - подключиться к серверу
// - отправить выбранный жест
// - дождаться от сервера состояния игрока (выиграл / проиграл / ничья)

#include <tcp_client.hpp>
#include <rps_game.hpp>

#include <iostream>
#include <exception>
#include <stdexcept>
#include <string>

int main()
{
    try
    {
        std::cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:" << std::endl;

        std::string line;
        std::getline(std::cin, line);

        std::size_t colon = line.find(':');
        if (colon == std::string::npos)
        {
            throw std::invalid_argument("wrong IP address format");
        }
        std::string address = line.substr(0, colon);
        unsigned long port = std::stoul(line.substr(colon + 1));
        if (port > 65535)
        {
            throw std::invalid_argument("port is out of range");
        }

        TcpClient client;
        client.connect(address, static_cast<std::uint16_t>(port));
        std::cout << "Connected!" << std::endl;

        // Просим игрока выбрать жест, пока он не введет корректный
        std::optional<Gesture> gesture;
        while (!gesture)
        {
            std::cout << "Your choice: [R]ock, [S]cissors, [P]aper: " << std::flush;
            if (!std::getline(std::cin, line))
            {
                throw std::runtime_error("input closed");
            }
            if (!line.empty())
            {
                gesture = parseGesture(line[0]);
            }
        }

        client.send(std::string(1, toChar(*gesture)));
        std::cout << "You chose " << toName(*gesture) << ". Waiting for the opponent..." << std::endl;

        // Ждем ответ сервера с состоянием игрока
        std::string answer = client.receive(16);
        if (answer == "WIN")
        {
            std::cout << "You win!" << std::endl;
        }
        else if (answer == "LOSE")
        {
            std::cout << "You lose!" << std::endl;
        }
        else if (answer == "DRAW")
        {
            std::cout << "Draw!" << std::endl;
        }
        else
        {
            std::cout << "Game cancelled by server" << std::endl;
            return 1;
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error occured: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
