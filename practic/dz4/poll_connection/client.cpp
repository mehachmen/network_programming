// Это реализация клиента чата БЕЗ потоков, на опросе (poll). Для него необходимо:
// - создать файловый дескриптор сокета
// - подключиться по адресу и прикрепить подключение к сокету
// - отправить серверу имя пользователя, а затем поток сообщений
// - в ОДНОМ потоке с помощью poll ожидать либо ввода с клавиатуры,
//   либо сообщения от сервера, чтобы писать и читать можно было в любой момент

#include <network_common.hpp>

#include <csignal>
#include <iostream>
#include <string>
#include <cstring>
#include <exception>
using namespace std;

int main()
{
    Startup();

    // Если сервер отключился, send по умолчанию завершит клиента сигналом SIGPIPE
    // Игнорируем его - тогда send просто вернет ошибку
    signal(SIGPIPE, SIG_IGN);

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

    // Следим сразу за двумя источниками: клавиатурой (стандартный ввод) и сокетом сервера
    pollfd_t pollStruct[2]
    {
        { .fd = STDIN_FILENO, .events = POLLIN, .revents = 0 },
        { .fd = sock, .events = POLLIN, .revents = 0 },
    };

    char data[1024];
    while (true)
    {
        // Ждем, пока что-то не произойдет на клавиатуре или на сокете
        int n = poll(pollStruct, 2, -1);
        if (n < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            cerr << "poll interrupted" << endl;
            break;
        }

        // Пользователь ввел строку - отправляем на сервер
        if (pollStruct[0].revents & (POLLIN | POLLHUP))
        {
            // Вводим значения, пока не отправим Ctrl + D (Ctrl + C) или не введем .exit
            getline(cin, line);
            if (line == ".exit" || cin.eof())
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
                cerr << "Server closed the connection" << endl;
                break;
            }
        }

        // Пришло сообщение от сервера - выводим на экран
        if (pollStruct[1].revents & (POLLIN | POLLHUP | POLLERR))
        {
            ssize_t bytes = recv(sock, data, static_cast<netsize_t>(sizeof(data)), 0);
            if (bytes <= 0)
            {
                // В отличие от версии на потоках, здесь не нужно ждать нажатия Enter:
                // мы не заблокированы на вводе, поэтому узнаем об отключении сервера сразу
                cout << "Server closed the connection" << endl;
                break;
            }

            // Сервер уже добавил к каждому сообщению перевод строки, поэтому выводим данные как есть
            cout.write(data, bytes);
            cout.flush();
        }
    }

    close(sock);

    Cleanup();
    return 0;
}
