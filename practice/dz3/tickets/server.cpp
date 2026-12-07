// Компилируется правильно - ошибки из-за ближних папок

// Сервер системы заявок в техподдержку.
// Порядок работы:
// - принимать подключения клиентов (по одному)
// - получать от клиента сериализованные заявки и десериализовать их
// - выводить заявку в консоль и дописывать ее в файл

#include <tcp_server.hpp>
#include <ticket.hpp>

#include <ctime>
#include <exception>
#include <fstream>
#include <iostream>
#include <string>

namespace
{
    std::string currentTime()
    {
        std::time_t now = std::time(nullptr);
        char buf[32];
        std::tm tmv{};
#if defined(_WIN32)
        localtime_s(&tmv, &now);
#else
        localtime_r(&now, &tmv);
#endif
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
        return buf;
    }

    // Читает одну заявку из соединения: заголовок с длиной, затем тело
    Ticket receiveTicket(TcpConnection& client)
    {
        std::uint32_t size = Ticket::parseHeader(client.receiveExact(4));
        return Ticket::deserialize(client.receiveExact(size));
    }

    // Обслуживает одного клиента, пока он не отключится
    void serve(TcpConnection& client, std::ofstream& file, unsigned& counter)
    {
        while (true)
        {
            try
            {
                Ticket ticket = receiveTicket(client);
                ++counter;

                std::cout << "--- Ticket #" << counter << " (" << currentTime() << ") ---\n"
                          << ticket << std::endl;

                // Дополнительно: та же заявка пишется в файл
                file << "--- Ticket #" << counter << " (" << currentTime() << ") ---\n"
                     << ticket << std::endl;
                file.flush();
            }
            catch (const std::exception& e)
            {
                // Клиент отключился (штатно или нет) либо прислал некорректные данные
                std::cout << "Client disconnected: " << e.what() << std::endl;
                return;
            }
        }
    }
}

int main(int argc, char* argv[])
{
    try
    {
        // ./server [адрес] [порт] [файл]
        const std::string address = argc > 1 ? argv[1] : "127.0.0.1";
        const unsigned long port = argc > 2 ? std::stoul(argv[2]) : 12345;
        const std::string path = argc > 3 ? argv[3] : "tickets.txt";
        if (port > 65535)
        {
            throw std::invalid_argument("port is out of range");
        }

        // Файл открывается на дозапись, чтобы заявки не пропадали между запусками
        std::ofstream file(path, std::ios::app);
        if (!file)
        {
            throw std::runtime_error("cannot open file " + path);
        }

        TcpServer server(address, static_cast<std::uint16_t>(port), 5);
        std::cout << "Started listening connections on " << address << ":" << port
                  << ", tickets are saved to " << path << std::endl;

        unsigned counter = 0;
        while (true)
        {
            TcpConnection client = server.accept();
            std::cout << "Client connected" << std::endl;
            serve(client, file, counter);
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error occured: " << e.what() << std::endl;
        return 1;
    }
}
