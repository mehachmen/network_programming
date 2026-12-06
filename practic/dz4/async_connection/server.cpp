// Это реализация сервера чата с обработкой подключений в потоках. Для него необходимо:
// - создать файловый дескриптор сокета
// - закрепить сетевой адрес за сокетом
// - начать прослушивание сокета
// - принимать соединения, и для КАЖДОГО клиента запускать отдельный поток
// - в потоке получить от клиента имя пользователя, а затем поток его сообщений
// - выводить полученные данные на экран
// - пересылать сообщение каждого клиента всем остальным клиентам, кроме него самого

#include <network_common.hpp>

#include <algorithm>
#include <csignal>
#include <iostream>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
using namespace std;

// Все потоки выводят данные в одну и ту же консоль. Без синхронизации строки от разных
// клиентов могли бы перемешаться, поэтому каждый вывод выполняется под мьютексом
mutex coutMutex;

// Список дескрипторов всех подключенных клиентов. Он общий для всех потоков: каждый поток
// должен знать всех клиентов, чтобы переслать им сообщение. Потоки одновременно читают список
// (при рассылке) и меняют его (при подключении и отключении), поэтому доступ к нему
// защищен отдельным мьютексом
mutex clientsMutex;
vector<socket_t> clients;

// Пересылаем сообщение всем клиентам, кроме отправителя
void Broadcast(socket_t from, const string& message)
{
    lock_guard lock(clientsMutex);
    for (socket_t other : clients)
    {
        // В списке есть и сам отправитель, ему его же сообщение отправлять не нужно
        if (other == from)
        {
            continue;
        }

        // Ошибку отправки не обрабатываем: если клиент отключился, его собственный поток
        // увидит это при следующем recv и сам уберет клиента из списка
        send(other, message.c_str(), static_cast<netsize_t>(message.size()), 0);
    }
}

// Убираем клиента из общего списка и закрываем его сокет
// Порядок важен: сначала удаляем из списка, потом закрываем. Иначе другой поток мог бы
// отправить данные в уже закрытый (а то и переиспользованный новым клиентом) дескриптор
void Disconnect(socket_t client)
{
    {
        lock_guard lock(clientsMutex);
        clients.erase(remove(clients.begin(), clients.end(), client), clients.end());
    }
    close(client);
}

// Функция, которая работает в отдельном потоке и обслуживает одного клиента
// Адрес передается по значению: каждый поток получает свою копию строки. Ссылка на локальную
// переменную из цикла accept была бы опасна - переменная уничтожится раньше, чем поток закончит работу
void HandleConnection(socket_t client, string address)
{
    char data[1024];

    // Первое, что присылает клиент, - это имя пользователя
    ssize_t bytes = recv(client, data, static_cast<netsize_t>(sizeof(data)), 0);
    if (bytes <= 0)
    {
        {
            lock_guard lock(coutMutex);
            cout << address << " disconnected without sending a name" << endl;
        }
        Disconnect(client);
        return;
    }
    string username(data, static_cast<size_t>(bytes));

    {
        lock_guard lock(coutMutex);
        cout << username << " (" << address << ") joined the chat" << endl;
    }

    // Все дальнейшие данные от этого клиента - это поток его сообщений
    while (true)
    {
        bytes = recv(client, data, static_cast<netsize_t>(sizeof(data)), 0);
        if (bytes <= 0)
        {
            // 0 - клиент закрыл соединение, меньше 0 - ошибка. В обоих случаях работу с ним заканчиваем
            break;
        }

        string text(data, static_cast<size_t>(bytes));

        {
            lock_guard lock(coutMutex);
            cout << username << ": " << text << endl;
        }

        // Пересылаем сообщение остальным клиентам. В конце добавляем перевод строки: клиент
        // выводит полученное как есть, и даже если TCP склеит два сообщения в одно, на экране
        // они все равно окажутся на разных строках
        Broadcast(client, username + ": " + text + "\n");
    }

    {
        lock_guard lock(coutMutex);
        cout << username << " left the chat" << endl;
    }

    // Клиент закончил общение - убираем его из списка и закрываем сокет
    Disconnect(client);
}

int main()
{
    Startup();

#ifndef _WIN32
    // Если клиент отключился, а мы успели отправить ему данные, send по умолчанию
    // завершит весь сервер сигналом SIGPIPE. Игнорируем его - send просто вернет ошибку
    signal(SIGPIPE, SIG_IGN);
#endif

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        cerr << "Error creating socket: " << strerror( errno ) << endl;
        return 1;
    }

#ifndef _WIN32
    // Разрешаем сразу переиспользовать адрес после перезапуска сервера,
    // иначе bind может вернуть "Address already in use"
    int reuse = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#endif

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

    while (true)
    {
        // Сюда accept запишет адрес подключившегося клиента. socklen нужно заранее задать равным
        // размеру структуры: accept читает это значение как размер доступного буфера
        sockaddr_in clientAddress{};
        socklen_t socklen = sizeof(clientAddress);

        // Принимаем подключение, а если его нет - блокируемся и ждем
        socket_t client = accept(sock, reinterpret_cast< sockaddr* >( &clientAddress ), &socklen);
        if (client == INVALID_SOCKET)
        {
            cerr << "Error accepting client: " << strerror( errno ) << endl;
            break;
        }

        // Превращаем адрес клиента в строку вида 127.0.0.1:54321
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddress.sin_addr, ip, sizeof(ip));
        string clientName = string(ip) + ":" + to_string(ntohs(clientAddress.sin_port));

        {
            lock_guard lock(coutMutex);
            cout << "Connected " << clientName << endl;
        }

        // Добавляем клиента в общий список ДО запуска потока: так он сразу виден всем остальным потокам
        {
            lock_guard lock(clientsMutex);
            clients.push_back(client);
        }

        // Запускаем отдельный поток для этого клиента и отсоединяем его (detach):
        // поток работает сам по себе и завершится, когда клиент отключится
        thread(HandleConnection, client, clientName).detach();
    }

    close(sock);

    Cleanup();
    return 0;
}
