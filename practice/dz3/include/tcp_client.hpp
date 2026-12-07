#pragma once
// Компилируется правильно - ошибки из-за ближних папок

// TcpClient - клиентская сторона TCP-взаимодействия.
// Приватно наследует TcpSocket, а нужные операции открывает через using,
// поэтому серверные функции (bind, listen, accept) клиенту недоступны.

#include <tcp_socket.hpp>

class TcpClient : private TcpSocket
{
public:
    TcpClient() = default;

    using TcpSocket::connect;
    using TcpSocket::send;
    using TcpSocket::receive;
    using TcpSocket::receiveBytes;
    using TcpSocket::receiveExact;
    using TcpSocket::isOpen;
    using TcpSocket::close;
};
