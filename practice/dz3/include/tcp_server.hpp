#pragma once
// Компилируется правильно - ошибки из-за ближних папок

// TcpConnection - принятое сервером соединение с одним клиентом.
// TcpServer     - серверная сторона: слушающий сокет, принимающий подключения.
//
// Оба класса приватно наследуют TcpSocket и открывают через using только
// то, что нужно по смыслу (у соединения нет bind/listen/accept, у сервера
// нет send/receive - данные обмениваются через TcpConnection).

#include <tcp_socket.hpp>

#include <cstdint>
#include <string>
#include <utility>

class TcpConnection : private TcpSocket
{
public:
    explicit TcpConnection(TcpSocket&& socket)
        : TcpSocket(std::move(socket))
    {
    }

    using TcpSocket::send;
    using TcpSocket::receive;
    using TcpSocket::receiveBytes;
    using TcpSocket::receiveExact;
    using TcpSocket::isOpen;
    using TcpSocket::close;
};

class TcpServer : private TcpSocket
{
public:
    // Создает сокет, закрепляет его за адресом и начинает прослушивание
    TcpServer(const std::string& address, std::uint16_t port, int backlog = 1)
    {
        bind(address, port);
        listen(backlog);
    }

    // Ждет подключения клиента и возвращает объект соединения с ним
    TcpConnection accept()
    {
        return TcpConnection(TcpSocket::accept());
    }

    using TcpSocket::isOpen;
    using TcpSocket::close;
};
