#pragma once

#ifndef SERIALIZED_DATA_HPP
#define SERIALIZED_DATA_HPP

#include <string>
#include <iostream>
#include <cstdint>
#include <network_common.hpp>

// Цвет текста - это числа, которые подставляются в ANSI-последовательность "\033[<цвет>m"
// Тип зафиксирован как int32_t, чтобы на любой платформе размер цвета при передаче был ровно 4 байта
enum Color : int32_t
{
    DEFAULT = 0,
    RED = 91,
    GREEN = 92,
    YELLOW = 93
};

class Data
{
public:
    Data(std::string line, Color color = DEFAULT)
        : line_(std::move(line))
        , color_(color)
    {}

    void SendTo(socket_t sock)
    {
        size_t size = line_.size();
        static_assert(sizeof(size) == 8);

        // Отправка и принятие данных в сетевой инфраструктуре происходит в порядке байт от старшего к младшему (Big-Endian)
        // Для разной длины данных используются свои функции конвертации:
        // 16 байт  - htons/ntohs   (типы данных short, int16_t и их беззнаковые эквиваленты)
        // 32 байта - htonl/ntohl   (типы данных int, int32_t и их беззнаковые эквиваленты)
        // 64 байта - htonll/ntohll (типы данных long, long long, size_t, int64_t и их беззнаковые эквиваленты)
        size_t netsize = htonll(size);
        ssize_t bytes = send(sock, reinterpret_cast<char*>(&netsize), static_cast<netsize_t>(sizeof(netsize)), 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }

        // Цвет - это 32-битное число, поэтому для него используем htonl
        // htonl работает с беззнаковым типом, так что сначала приводим цвет к uint32_t
        static_assert(sizeof(color_) == 4);
        uint32_t netcolor = htonl(static_cast<uint32_t>(color_));
        bytes = send(sock, reinterpret_cast<char*>(&netcolor), static_cast<netsize_t>(sizeof(netcolor)), 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }

        bytes = send(sock, line_.c_str(), size, 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }
    }

    static Data ReceiveFrom(socket_t sock)
    {
        size_t netsize;
        ssize_t bytes = recv(sock, reinterpret_cast<char*>(&netsize), static_cast<netsize_t>(sizeof(netsize)), 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }

        size_t size = ntohll(netsize);

        // Данные нужно принимать в том же порядке, в котором их отправили: длина, цвет, текст
        uint32_t netcolor;
        bytes = recv(sock, reinterpret_cast<char*>(&netcolor), static_cast<netsize_t>(sizeof(netcolor)), 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }

        Color color = static_cast<Color>(ntohl(netcolor));

        std::string line(size, '\0');
        bytes = recv(sock, line.data(), size, 0 );
        if (bytes <= 0)
        {
            throw std::exception{};
        }

        return Data(line, color);
    }

    const std::string& GetLine() const
    {
        return line_;
    }

    Color GetColor() const
    {
        return color_;
    }

    friend std::ostream& operator<<(std::ostream& s, const Data& data)
    {
        return s << data.line_;
    }

private:
    std::string line_;
    Color color_;
};

#endif // SERIALIZED_DATA_HPP
