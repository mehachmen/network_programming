// Реализация TcpSocket. Только здесь используются низкоуровневые
// примитивы интерфейса сокетов Беркли и платформенные заголовки.

#include <tcp_socket.hpp>
#include <network_common.hpp>

#include <cerrno>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace
{
    int lastError()
    {
#if defined(_WIN32) || defined(WIN32)
        return WSAGetLastError();
#else
        return errno;
#endif
    }

    // Бросает исключение с кодом последней сетевой ошибки
    [[noreturn]] void fail(const char* what)
    {
        throw std::system_error(lastError(), std::system_category(), what);
    }

    // Преобразует строковый адрес и порт во внутреннее представление
    sockaddr_in makeAddress(const std::string& address, std::uint16_t port)
    {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        // htons - Host TO Network Short: перевод порядка байт в сетевой (Big Endian)
        addr.sin_port = htons(port);
        if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) != 1)
        {
            throw std::invalid_argument("Invalid IPv4 address: " + address);
        }
        return addr;
    }

#if defined(_WIN32) || defined(WIN32)
    // Загрузка/выгрузка WinAPI сокетов по принципу RAII (один раз на процесс)
    struct WsaGuard
    {
        WsaGuard()
        {
            WSADATA wsaData{};
            if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
            {
                throw std::runtime_error("WSAStartup failed");
            }
        }
        ~WsaGuard() { WSACleanup(); }
    };
#endif

#ifdef MSG_NOSIGNAL
    // Чтобы запись в закрытое соединение давала ошибку, а не сигнал SIGPIPE
    constexpr int kSendFlags = MSG_NOSIGNAL;
#else
    constexpr int kSendFlags = 0;
#endif

    socket_t toNative(std::intptr_t handle)
    {
        return static_cast<socket_t>(handle);
    }
}

TcpSocket::TcpSocket()
{
#if defined(_WIN32) || defined(WIN32)
    static WsaGuard guard;
#endif
    // AF_INET - IPv4, SOCK_STREAM - потоковый сокет (TCP), 0 - протокол по умолчанию
    socket_t sock = ::socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        fail("Error creating socket");
    }
    handle_ = static_cast<std::intptr_t>(sock);
}

TcpSocket::TcpSocket(std::intptr_t handle) noexcept
    : handle_(handle)
{
}

TcpSocket::~TcpSocket()
{
    close();
}

TcpSocket::TcpSocket(TcpSocket&& other) noexcept
    : handle_(std::exchange(other.handle_, kInvalidHandle))
{
}

TcpSocket& TcpSocket::operator=(TcpSocket&& other) noexcept
{
    if (this != &other)
    {
        close();
        handle_ = std::exchange(other.handle_, kInvalidHandle);
    }
    return *this;
}

bool TcpSocket::isOpen() const noexcept
{
    return handle_ != kInvalidHandle;
}

void TcpSocket::close() noexcept
{
    if (isOpen())
    {
        ::close(toNative(handle_));
        handle_ = kInvalidHandle;
    }
}

void TcpSocket::ensureOpen() const
{
    if (!isOpen())
    {
        throw std::logic_error("Socket is closed");
    }
}

void TcpSocket::bind(const std::string& address, std::uint16_t port)
{
    ensureOpen();
    sockaddr_in addr = makeAddress(address, port);

#if !defined(_WIN32) && !defined(WIN32)
    // Позволяет быстро перезапускать сервер на том же порту
    int enable = 1;
    ::setsockopt(toNative(handle_), SOL_SOCKET, SO_REUSEADDR, &enable, sizeof(enable));
#endif

    if (::bind(toNative(handle_), reinterpret_cast<const sockaddr*>(&addr),
               static_cast<socklen_t>(sizeof(addr))) == -1)
    {
        fail("Error binding socket");
    }
}

void TcpSocket::listen(int backlog)
{
    ensureOpen();
    // backlog - максимальное количество подключений в очереди ожидания
    if (::listen(toNative(handle_), backlog) == -1)
    {
        fail("Error listening socket");
    }
}

TcpSocket TcpSocket::accept()
{
    ensureOpen();
    socket_t client = ::accept(toNative(handle_), nullptr, nullptr);
    if (client == INVALID_SOCKET)
    {
        fail("Error accepting client");
    }
    return TcpSocket(static_cast<std::intptr_t>(client));
}

void TcpSocket::connect(const std::string& address, std::uint16_t port)
{
    ensureOpen();
    sockaddr_in addr = makeAddress(address, port);
    if (::connect(toNative(handle_), reinterpret_cast<const sockaddr*>(&addr),
                  static_cast<socklen_t>(sizeof(addr))) == -1)
    {
        fail("Error connecting to server");
    }
}

void TcpSocket::sendAll(const char* data, std::size_t size)
{
    ensureOpen();
    std::size_t sent = 0;
    while (sent < size)
    {
        auto bytes = ::send(toNative(handle_), data + sent,
                            static_cast<netsize_t>(size - sent), kSendFlags);
        if (bytes < 0)
        {
            fail("Error sending data");
        }
        if (bytes == 0)
        {
            throw std::runtime_error("Error sending data: connection closed");
        }
        sent += static_cast<std::size_t>(bytes);
    }
}

std::size_t TcpSocket::receiveSome(char* buffer, std::size_t size)
{
    ensureOpen();
    auto bytes = ::recv(toNative(handle_), buffer, static_cast<netsize_t>(size), 0);
    if (bytes < 0)
    {
        fail("Error receiving data");
    }
    return static_cast<std::size_t>(bytes);
}

void TcpSocket::send(const std::string& data)
{
    sendAll(data.data(), data.size());
}

void TcpSocket::send(const std::vector<char>& data)
{
    sendAll(data.data(), data.size());
}

std::string TcpSocket::receive(std::size_t maxSize)
{
    std::string result(maxSize, '\0');
    result.resize(receiveSome(result.data(), maxSize));
    return result;
}

std::vector<char> TcpSocket::receiveBytes(std::size_t maxSize)
{
    std::vector<char> result(maxSize);
    result.resize(receiveSome(result.data(), maxSize));
    return result;
}

std::vector<char> TcpSocket::receiveExact(std::size_t size)
{
    std::vector<char> result(size);
    std::size_t received = 0;
    while (received < size)
    {
        std::size_t bytes = receiveSome(result.data() + received, size - received);
        if (bytes == 0)
        {
            throw std::runtime_error("Connection closed while receiving data");
        }
        received += bytes;
    }
    return result;
}
