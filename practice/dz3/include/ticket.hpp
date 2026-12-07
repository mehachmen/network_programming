#pragma once

// Заявка в техподдержку и ее сериализация в поток байт.
//
// Формат сообщения (все числа - в сетевом порядке байт, Big Endian):
//
//   +----------------+---------------------------------------------+
//   | uint32  size   | длина тела (всех полей ниже) в байтах       |
//   +----------------+---------------------------------------------+
//   | uint32  n      | длина имени заявителя                       |
//   | char[n]        | имя заявителя (UTF-8, без завершающего 0)   |
//   | uint32  m      | длина описания                              |
//   | char[m]        | описание проблемы                           |
//   | uint32         | приоритет (Priority)                        |
//   | uint64         | время решения в часах: биты double (IEEE754)|
//   +----------------+---------------------------------------------+
//
// Строки передаются с префиксом длины, потому что TCP - это поток байт без
// границ сообщений. Числа записываются вручную по байтам, поэтому формат не
// зависит ни от платформы, ни от порядка байт процессора.

#include <bit>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

enum class Priority : std::uint32_t
{
    Low = 1,
    Medium = 2,
    High = 3,
    Critical = 4
};

inline std::string toString(Priority p)
{
    switch (p)
    {
    case Priority::Low:      return "Low";
    case Priority::Medium:   return "Medium";
    case Priority::High:     return "High";
    case Priority::Critical: return "Critical";
    }
    return "Unknown";
}

inline bool isValidPriority(std::uint32_t value)
{
    return value >= static_cast<std::uint32_t>(Priority::Low)
        && value <= static_cast<std::uint32_t>(Priority::Critical);
}

class Ticket
{
public:
    // Верхняя граница размера сообщения - защита сервера от мусорных данных
    static constexpr std::uint32_t kMaxBodySize = 1024 * 1024;

    Ticket(std::string author, std::string description, Priority priority, double hours)
        : author_(std::move(author))
        , description_(std::move(description))
        , priority_(priority)
        , hours_(hours)
    {
        if (!std::isfinite(hours_) || hours_ < 0.0)
        {
            throw std::invalid_argument("hours must be a non-negative finite number");
        }
    }

    const std::string& author() const { return author_; }
    const std::string& description() const { return description_; }
    Priority priority() const { return priority_; }
    double hours() const { return hours_; }

    // Сериализация: заголовок с длиной тела + тело
    std::vector<char> serialize() const
    {
        std::vector<char> body;
        writeString(body, author_);
        writeString(body, description_);
        writeU32(body, static_cast<std::uint32_t>(priority_));
        // IEEE754: берем побитовое представление double как uint64
        static_assert(std::numeric_limits<double>::is_iec559, "IEEE754 double is required");
        writeU64(body, std::bit_cast<std::uint64_t>(hours_));

        if (body.size() > kMaxBodySize)
        {
            throw std::length_error("ticket is too large");
        }

        std::vector<char> message;
        writeU32(message, static_cast<std::uint32_t>(body.size()));
        message.insert(message.end(), body.begin(), body.end());
        return message;
    }

    // Размер тела из 4-байтового заголовка
    static std::uint32_t parseHeader(const std::vector<char>& header)
    {
        if (header.size() != 4)
        {
            throw std::invalid_argument("bad header size");
        }
        std::size_t pos = 0;
        std::uint32_t size = readU32(header, pos);
        if (size > kMaxBodySize)
        {
            throw std::runtime_error("message is too large");
        }
        return size;
    }

    // Десериализация тела. Все чтения проверяют границы буфера
    static Ticket deserialize(const std::vector<char>& body)
    {
        std::size_t pos = 0;
        std::string author = readString(body, pos);
        std::string description = readString(body, pos);

        std::uint32_t priority = readU32(body, pos);
        if (!isValidPriority(priority))
        {
            throw std::runtime_error("unknown priority value");
        }

        double hours = std::bit_cast<double>(readU64(body, pos));
        if (pos != body.size())
        {
            throw std::runtime_error("extra bytes after ticket data");
        }
        return Ticket(std::move(author), std::move(description),
                      static_cast<Priority>(priority), hours);
    }

    // Человекочитаемый вывод (для консоли и файла)
    friend std::ostream& operator<<(std::ostream& s, const Ticket& t)
    {
        std::ostringstream hours;
        hours << std::fixed << std::setprecision(2) << t.hours_;
        return s << "Applicant:   " << t.author_ << "\n"
                 << "Problem:     " << t.description_ << "\n"
                 << "Priority:    " << toString(t.priority_) << "\n"
                 << "Time to fix: " << hours.str() << " h";
    }

private:
    static void writeU32(std::vector<char>& out, std::uint32_t v)
    {
        for (int shift = 24; shift >= 0; shift -= 8)
        {
            out.push_back(static_cast<char>((v >> shift) & 0xFF));
        }
    }

    static void writeU64(std::vector<char>& out, std::uint64_t v)
    {
        for (int shift = 56; shift >= 0; shift -= 8)
        {
            out.push_back(static_cast<char>((v >> shift) & 0xFF));
        }
    }

    static void writeString(std::vector<char>& out, const std::string& s)
    {
        if (s.size() > kMaxBodySize)
        {
            throw std::length_error("string is too long");
        }
        writeU32(out, static_cast<std::uint32_t>(s.size()));
        out.insert(out.end(), s.begin(), s.end());
    }

    static void need(const std::vector<char>& in, std::size_t pos, std::size_t count)
    {
        if (pos > in.size() || in.size() - pos < count)
        {
            throw std::runtime_error("ticket data is truncated");
        }
    }

    static std::uint32_t readU32(const std::vector<char>& in, std::size_t& pos)
    {
        need(in, pos, 4);
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i)
        {
            v = (v << 8) | static_cast<unsigned char>(in[pos++]);
        }
        return v;
    }

    static std::uint64_t readU64(const std::vector<char>& in, std::size_t& pos)
    {
        need(in, pos, 8);
        std::uint64_t v = 0;
        for (int i = 0; i < 8; ++i)
        {
            v = (v << 8) | static_cast<unsigned char>(in[pos++]);
        }
        return v;
    }

    static std::string readString(const std::vector<char>& in, std::size_t& pos)
    {
        std::uint32_t size = readU32(in, pos);
        need(in, pos, size);
        std::string s(in.data() + pos, size);
        pos += size;
        return s;
    }

    std::string author_;
    std::string description_;
    Priority priority_;
    double hours_;
};
