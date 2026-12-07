// Клиент системы заявок в техподдержку.
// Порядок работы:
// - подключиться к серверу
// - запросить у пользователя имя, описание, приоритет и время решения
// - сериализовать заявку и отправить на сервер

#include <tcp_client.hpp>
#include <ticket.hpp>

#include <iostream>
#include <exception>
#include <stdexcept>
#include <string>

namespace
{
    // Читает строку; при закрытии ввода (Ctrl+D) бросает исключение
    std::string readLine(const std::string& prompt)
    {
        std::cout << prompt << std::flush;
        std::string line;
        if (!std::getline(std::cin, line))
        {
            throw std::runtime_error("input closed");
        }
        return line;
    }

    // Спрашивает непустую строку, пока не введут
    std::string askText(const std::string& prompt)
    {
        while (true)
        {
            std::string line = readLine(prompt);
            if (!line.empty())
            {
                return line;
            }
            std::cout << "The value must not be empty" << std::endl;
        }
    }

    Priority askPriority()
    {
        while (true)
        {
            std::string line = readLine("Priority [1 - Low, 2 - Medium, 3 - High, 4 - Critical]: ");
            try
            {
                std::size_t used = 0;
                int value = std::stoi(line, &used);
                if (used == line.size() && value >= 1 && value <= 4)
                {
                    return static_cast<Priority>(value);
                }
            }
            catch (const std::exception&)
            {
            }
            std::cout << "Enter a number from 1 to 4" << std::endl;
        }
    }

    double askHours()
    {
        while (true)
        {
            std::string line = readLine("Time to fix, hours (e.g. 2.5): ");
            // Допускаем запятую как десятичный разделитель
            for (char& c : line)
            {
                if (c == ',')
                {
                    c = '.';
                }
            }
            try
            {
                std::size_t used = 0;
                double value = std::stod(line, &used);
                if (used == line.size() && std::isfinite(value) && value >= 0.0)
                {
                    return value;
                }
            }
            catch (const std::exception&)
            {
            }
            std::cout << "Enter a non-negative number" << std::endl;
        }
    }
}

int main()
{
    try
    {
        std::string line = readLine("Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:\n");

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
        std::cout << "Connected!" << std::endl;

        while (true)
        {
            std::string author = askText("Applicant name: ");
            std::string description = askText("Problem description: ");
            Priority priority = askPriority();
            double hours = askHours();

            // Сериализуем заявку и отправляем одним сообщением
            Ticket ticket(author, description, priority, hours);
            client.send(ticket.serialize());
            std::cout << "Ticket sent." << std::endl;

            std::string again = readLine("Send another ticket? [y/N]: ");
            if (again != "y" && again != "Y")
            {
                break;
            }
        }
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error occured: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
