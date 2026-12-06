// Это реализация клиента на основе класса TcpClient.

#include <tcp_client.hpp>

#include <iostream>
#include <string>
#include <exception>
#include <stdexcept>

int main()
{
    try
    {
        // На этом этапе пользователь вводит адрес сервера, к которому нужно подключиться
        // Например, 127.0.0.1:12345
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

        std::cout << "Connected, start writing messages!" << std::endl;

        while (true)
        {
            // Вводим значения, пока не отправим Ctrl + D (Ctrl + C) или не введем .exit
            std::getline(std::cin, line);
            if (line == ".exit" || std::cin.eof())
            {
                break;
            }
            client.send(line);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error occured: " << e.what() << std::endl;
        return 1;
    }

    // Сокет закрылся сам при выходе из области видимости клиента
    return 0;
}
