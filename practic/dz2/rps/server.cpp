// Сервер игры "Камень-ножницы-бумага" для двух игроков.
// Порядок работы:
// - принять два последовательных подключения
// - получить от каждого игрока выбранный жест
// - определить победителя и отправить каждому игроку его состояние

#include <tcp_server.hpp>
#include <rps_game.hpp>

#include <iostream>
#include <exception>
#include <optional>
#include <string>

namespace
{
    // Читает жест игрока. Пустой результат - игрок отключился или прислал мусор
    std::optional<Gesture> readGesture(TcpConnection& player)
    {
        std::string data = player.receive(16);
        if (data.empty())
        {
            return std::nullopt;
        }
        return parseGesture(data[0]);
    }

    // Отправка, не бросающая исключение (второй игрок мог уже отключиться)
    void trySend(TcpConnection& player, const std::string& message)
    {
        try
        {
            player.send(message);
        }
        catch (const std::exception&)
        {
        }
    }
}

int main(int argc, char* argv[])
{
    try
    {
        // Адрес и порт можно передать аргументами: ./rps_server [адрес] [порт]
        const std::string address = argc > 1 ? argv[1] : "127.0.0.1";
        const unsigned long port = argc > 2 ? std::stoul(argv[2]) : 12345;
        if (port > 65535)
        {
            throw std::invalid_argument("port is out of range");
        }

        // Очередь на 2 подключения: оба игрока подключаются друг за другом
        TcpServer server(address, static_cast<std::uint16_t>(port), 2);
        std::cout << "Started listening connections on " << address << ":" << port << std::endl;

        // Ждем подключения обоих игроков
        TcpConnection player1 = server.accept();
        std::cout << "Player 1 connected, waiting for player 2..." << std::endl;
        TcpConnection player2 = server.accept();
        std::cout << "Player 2 connected, waiting for gestures..." << std::endl;

        // Ждем жесты от обоих игроков
        std::optional<Gesture> g1 = readGesture(player1);
        std::optional<Gesture> g2 = readGesture(player2);

        if (!g1 || !g2)
        {
            std::cerr << "Game cancelled: a player disconnected or sent wrong data" << std::endl;
            trySend(player1, "ERROR");
            trySend(player2, "ERROR");
            return 1;
        }

        // Определяем победителя и сообщаем каждому игроку его состояние
        Outcome outcome1 = judge(*g1, *g2);
        Outcome outcome2 = judge(*g2, *g1);

        std::cout << "Player 1: " << toName(*g1) << " (" << toString(outcome1) << "), "
                  << "Player 2: " << toName(*g2) << " (" << toString(outcome2) << ")" << std::endl;

        player1.send(toString(outcome1));
        player2.send(toString(outcome2));
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error occured: " << e.what() << std::endl;
        return 1;
    }

    // Все сокеты закрылись сами при выходе из области видимости
    return 0;
}
