// Это реализация сервера на основе классов TcpServer и TcpConnection.
// Все шаги (создание сокета, bind, listen, accept, recv, закрытие сокета)
// теперь выполняются внутри классов, а закрытие - автоматически по RAII.

#include <tcp_server.hpp>

#include <iostream>
#include <exception>

int main()
{
    try
    {
        // Например, 127.0.0.1:12345
        // По хорошему, этот адрес должен быть не петлей, но для теста сойдет
        const std::string address = "127.0.0.1";
        const std::uint16_t port = 12345;

        // Создаем сокет, закрепляем за адресом и начинаем прослушивание
        TcpServer server(address, port);
        std::cout << "Started listening connections on " << address << ":" << port << std::endl;

        // Принимаем подключение, а если его нет - блокируемся и ждем
        TcpConnection client = server.accept();

        while (true)
        {
            // Пустая строка означает, что клиент закрыл соединение
            std::string data = client.receive(64);
            if (data.empty())
            {
                break;
            }
            std::cout << data << std::endl;
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << std::endl;
        return 1;
    }

    // Сокеты client и server закрылись сами при выходе из области видимости
    return 0;
}
