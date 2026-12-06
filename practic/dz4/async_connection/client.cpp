// Это реализация клиента чата. Для него необходимо:
// - создать файловый дескриптор сокета
// - подключиться по адресу и прикрепить подключение к сокету
// - отправить серверу имя пользователя, а затем поток сообщений
// - в ОТДЕЛЬНОМ потоке принимать сообщения от сервера, пока основной поток ждет ввода с клавиатуры

#include <network_common.hpp>

#include <atomic>
#include <iostream>
#include <string>
#include <cstring>
#include <exception>
#include <mutex>
#include <thread>
using namespace std;

#ifdef _WIN32
// В Windows константа для shutdown называется иначе
#define SHUT_RDWR SD_BOTH
#endif

// Флаг "клиент работает". Его читают и меняют сразу два потока, поэтому он atomic
atomic_bool running = true;

// Вывод в консоль ведут сразу два потока (основной и принимающий), поэтому он под мьютексом
mutex coutMutex;

// Функция, которая работает в отдельном потоке и принимает сообщения от сервера
void ReceiveMessages(socket_t sock)
{
    char data[1024];
    while (true)
    {
        ssize_t bytes = recv(sock, data, static_cast<netsize_t>(sizeof(data)), 0);
        if (bytes <= 0)
        {
            break;
        }

        // Сервер уже добавил к каждому сообщению перевод строки, поэтому выводим данные как есть
        lock_guard lock(coutMutex);
        cout.write(data, bytes);
        cout.flush();
    }

    // Сюда мы попадаем, когда соединение закрыто. Если клиент при этом все еще "работает", значит,
    // соединение закрыл сервер (а не мы сами по команде .exit)
    if (running)
    {
        lock_guard lock(coutMutex);
        cout << "Server closed the connection, press Enter to exit" << endl;
    }
    running = false;
}

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        cerr << "Error creating socket: " << strerror( errno ) << endl;
        return 1;
    }

    cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:" << endl;

    string line;
    getline(cin, line);

    string address;
    short port;
    try
    {
        size_t colon = line.find(':');
        if (colon == string::npos)
        {
            throw exception{};
        }
        address = line.substr(0, colon);
        port = static_cast<short>(stoi(line.substr(colon + 1)));
    }
    catch ( const exception& )
    {
        cerr << "Error occured: wrong IP address format" << endl;
        close(sock);
        return 1;
    }

    cout << "Enter your nickname:" << endl;

    string nickname;
    getline(cin, nickname);
    if (nickname.empty())
    {
        nickname = "Anonymous";
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    int rv = connect(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        cerr << "Error connecting to server: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    // Самым первым сообщением отправляем серверу имя пользователя
    if (send(sock, nickname.c_str(), static_cast<netsize_t>(nickname.size()), 0) <= 0)
    {
        cerr << "Error sending nickname: " << strerror( errno ) << endl;
        close(sock);
        return 1;
    }

    cout << "Connected, start writing messages!" << endl;

    // Запускаем поток, который будет принимать сообщения от сервера, пока мы вводим свои
    thread receiver(ReceiveMessages, sock);

    while (running)
    {
        // Вводим значения, пока не отправим Ctrl + D (Ctrl + C) или не введем .exit
        getline(cin, line);
        if (line == ".exit" || cin.eof())
        {
            break;
        }

        // Если пока мы ждали ввода, сервер отключился, отправлять уже некуда
        if (!running)
        {
            break;
        }

        // Пустые сообщения не отправляем
        if (line.empty())
        {
            continue;
        }

        // Отправляем сообщение на сервер
        if (send(sock, line.c_str(), static_cast<netsize_t>(line.size()), 0) <= 0)
        {
            lock_guard lock(coutMutex);
            cerr << "Server closed the connection" << endl;
            break;
        }
    }

    // Завершаем работу. Сначала говорим принимающему потоку, что останавливаемся мы сами,
    // потом закрываем соединение на чтение и запись: recv в принимающем потоке вернет 0 и поток закончится.
    // Без shutdown поток так и висел бы в recv, а join никогда бы не завершился
    running = false;
    shutdown(sock, SHUT_RDWR);
    receiver.join();

    close(sock);

    Cleanup();
    return 0;
}
