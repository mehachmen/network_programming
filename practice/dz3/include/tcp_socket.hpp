#pragma once

// Базовый класс TcpSocket - ООП-обертка над сокетом Беркли (TCP, IPv4).
//
// - Время жизни системного сокета равно времени жизни объекта (RAII):
//   сокет создается в конструкторе и закрывается в деструкторе.
// - Копирование запрещено (сокет - уникальный ресурс), перемещение разрешено.
// - Во внешнем интерфейсе нет указателей, Си-строк и платформенных типов,
//   а все ошибки сообщаются исключениями (std::system_error и т.д.).
// - Платформо-зависимый код (Windows/Unix) целиком спрятан в tcp_socket.cpp.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class TcpSocket
{
public:
    // Создает новый (еще не подключенный) TCP-сокет
    TcpSocket();

    // Закрывает сокет, если он еще открыт
    virtual ~TcpSocket();

    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    TcpSocket(TcpSocket&& other) noexcept;
    TcpSocket& operator=(TcpSocket&& other) noexcept;

    // Открыт ли сокет (после close() или перемещения - нет)
    bool isOpen() const noexcept;

    // Явно закрыть сокет (повторный вызов безопасен)
    void close() noexcept;

    // --- Серверная сторона ---
    void bind(const std::string& address, std::uint16_t port);
    void listen(int backlog = 1);
    // Блокируется до подключения клиента и возвращает сокет этого соединения
    TcpSocket accept();

    // --- Клиентская сторона ---
    void connect(const std::string& address, std::uint16_t port);

    // --- Обмен данными ---
    // Отправляет все данные целиком (при необходимости - несколькими вызовами send)
    void send(const std::string& data);
    void send(const std::vector<char>& data);

    // Принимает не более maxSize байт. Пустой результат означает,
    // что собеседник закрыл соединение
    std::string receive(std::size_t maxSize = 1024);
    std::vector<char> receiveBytes(std::size_t maxSize = 1024);

    // Принимает ровно size байт (TCP может отдавать данные частями, поэтому
    // читаем в цикле). Если соединение закрыто раньше - бросает исключение
    std::vector<char> receiveExact(std::size_t size);

private:
    // Платформенный дескриптор хранится в целом числе, достаточном и для
    // int (Unix), и для SOCKET (Windows); приведение выполняется в .cpp
    static constexpr std::intptr_t kInvalidHandle = -1;

    // Конструктор для accept(): принимает уже готовый дескриптор
    explicit TcpSocket(std::intptr_t handle) noexcept;

    void ensureOpen() const;
    void sendAll(const char* data, std::size_t size);
    std::size_t receiveSome(char* buffer, std::size_t size);

    std::intptr_t handle_ = kInvalidHandle;
};
