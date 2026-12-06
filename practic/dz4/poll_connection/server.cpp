// Это реализация сервера чата БЕЗ потоков, на опросе (poll). Для него необходимо:
// - создать файловый дескриптор сокета
// - закрепить сетевой адрес за сокетом
// - начать прослушивание сокета
// - в ОДНОМ потоке с помощью poll ожидать событий сразу на всех сокетах:
//   новое подключение, новые данные от клиента, отключение клиента
// - первое сообщение клиента считать его именем, остальные - сообщениями чата
// - выводить полученные данные на экран и пересылать сообщения всем клиентам, кроме отправителя
//
// Поведение полностью совпадает с версией на потоках (async_connection), отличается только устройство

#include <network_common.hpp>

#include <csignal>
#include <iostream>
#include <cstring>
#include <map>
#include <string>
#include <vector>
using namespace std;

// Информация о клиенте. Пока клиент не прислал имя, username пустой
struct ClientInfo
{
    string address;
    string username;
};

// Пересылаем сообщение всем клиентам, кроме отправителя
// Индекс 0 занимает слушающий сокет, поэтому клиенты начинаются с 1
void Broadcast(const vector<pollfd_t>& pollStruct, socket_t from, const string& message)
{
    for (size_t i = 1; i < pollStruct.size(); ++i)
    {
        // В массиве есть и сам отправитель, ему его же сообщение отправлять не нужно
        if (pollStruct[i].fd == from)
        {
            continue;
        }

        // Ошибку отправки не обрабатываем: если клиент отключился, poll сообщит об этом
        // на следующем обороте цикла, и мы сразу уберем его из массива
        send(pollStruct[i].fd, message.c_str(), static_cast<netsize_t>(message.size()), 0);
    }
}

int main()
{
    Startup();

    // Если клиент отключился, а мы успели отправить ему данные, send по умолчанию
    // завершит весь сервер сигналом SIGPIPE. Игнорируем его - send просто вернет ошибку
    signal(SIGPIPE, SIG_IGN);

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        cerr << "Error creating socket: " << strerror( errno ) << endl;
        return 1;
    }

    // Разрешаем сразу переиспользовать адрес после перезапуска сервера,
    // иначе bind может вернуть "Address already in use"
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    string address = "127.0.0.1";
    short port = 12345;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        cerr << "Error binding socket: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    // Очередь ожидающих подключений делаем максимальной, чтобы несколько клиентов могли
    // подключиться одновременно
    rv = listen(sock, SOMAXCONN);
    if (rv == -1)
    {
        cerr << "Error listening socket: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Started listening connections on " << address << ":" << port << endl;

    // Первым в массиве всегда идет слушающий сокет, его интересует только входящее подключение
    // Дальше в этот же массив добавляются сокеты клиентов
    vector<pollfd_t> pollStruct
    {
        {
            .fd = sock,
            .events = POLLIN,
            .revents = 0,
        }
    };

    // Дополнительные сведения о клиентах (адрес и имя) хранятся отдельно, по ключу - дескриптору сокета
    // Потоков нет, поэтому у каждого клиента нет своих локальных переменных, и состояние приходится хранить явно
    map<socket_t, ClientInfo> clients;

    char data[1024];
    while (true)
    {
        // poll блокируется, пока хотя бы на одном сокете не произойдет событие
        // -1 означает "ждать бесконечно"
        int n = poll(pollStruct.data(), pollStruct.size(), -1);
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            cerr << "poll interrupted" << endl;
            break;
        }

        // Событие на слушающем сокете - значит, кто-то хочет подключиться
        if (pollStruct[0].revents & POLLIN)
        {
            // Сюда accept запишет адрес подключившегося клиента. socklen нужно заранее задать равным
            // размеру структуры: accept читает это значение как размер доступного буфера
            sockaddr_in clientAddress{};
            socklen_t socklen = sizeof(clientAddress);

            socket_t client = accept(sock, reinterpret_cast< sockaddr* >( &clientAddress ), &socklen);
            if (client == INVALID_SOCKET)
            {
                cerr << "Error accepting client: " << strerror( errno ) << endl;
            }
            else
            {
                // Превращаем адрес клиента в строку вида 127.0.0.1:54321
                char ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &clientAddress.sin_addr, ip, sizeof(ip));
                string clientName = string(ip) + ":" + to_string(ntohs(clientAddress.sin_port));

                cout << "Connected " << clientName << endl;

                pollStruct.push_back(pollfd_t{ .fd = client, .events = POLLIN, .revents = 0 });
                clients[client] = ClientInfo{ clientName, "" };
            }
        }

        // Проверяем клиентов с конца, чтобы удаление клиента из массива
        // не сдвигало тех, кого мы еще не проверили
        for (size_t i = pollStruct.size(); i-- > 1; )
        {
            if (pollStruct[i].revents == 0)
            {
                continue;
            }

            socket_t client = pollStruct[i].fd;
            ClientInfo& info = clients.at(client);

            // Принимаем данные с клиента с помощью recv
            // В Unix для тех же целей можно использовать read()
            ssize_t bytes = recv(client, data, static_cast<netsize_t>(sizeof(data)), 0);
            if (bytes <= 0)
            {
                // Клиент отключился (или с сокетом что-то не так)
                if (info.username.empty())
                {
                    cout << info.address << " disconnected without sending a name" << endl;
                }
                else
                {
                    cout << info.username << " left the chat" << endl;
                }

                // Моментальное удаление: закрываем сокет и сразу убираем его из массива опроса,
                // поэтому в массиве не накапливаются закрытые дескрипторы (со значением -1)
                close(client);
                pollStruct.erase(pollStruct.begin() + static_cast<ptrdiff_t>(i));
                clients.erase(client);
                continue;
            }

            string text(data, static_cast<size_t>(bytes));

            // Первое, что присылает клиент, - это имя пользователя
            if (info.username.empty())
            {
                info.username = text;
                cout << info.username << " (" << info.address << ") joined the chat" << endl;
                continue;
            }

            // Все дальнейшие данные от этого клиента - это поток его сообщений
            cout << info.username << ": " << text << endl;

            // Пересылаем сообщение остальным клиентам. В конце добавляем перевод строки: клиент
            // выводит полученное как есть, и даже если TCP склеит два сообщения в одно, на экране
            // они все равно окажутся на разных строках
            Broadcast(pollStruct, client, info.username + ": " + text + "\n");
        }
    }

    // Закрываем все клиентские сокеты
    for (size_t i = 1; i < pollStruct.size(); ++i)
    {
        close(pollStruct[i].fd);
    }

    // Закрываем слушающий сокет
    close(sock);

    Cleanup();
    return 0;
}
