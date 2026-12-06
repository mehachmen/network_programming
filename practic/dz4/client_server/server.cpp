#include <iostream>
#include <cstring>
#include <cerrno>
#include <cstdint>
#include <utility>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

using namespace std;

int main(){
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == -1){
        cerr << "Could not create socket: " << strerror(errno) << endl;
        return 1;
    }

    uint16_t port = 12345;
    const char* ip = "127.0.0.1";

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, ip, &address.sin_addr);

    int rv = bind(sock, reinterpret_cast<sockaddr*>(&address), sizeof(sockaddr_in));
    if(rv == -1){
        cerr << "Could not bind socket to address: " << strerror(errno) << endl;
        close(sock);
        return 1;
    }

    rv = listen(sock, 2);
    if(rv == -1){
        cerr << "Could not listen socket: " << strerror(errno) << endl;
        close(sock);
        return 1;
    }
    cout << "started server on IP " << ip << ":" << port << endl;

    int client1 = accept(sock, nullptr, nullptr);
    if(client1 == -1){
        cerr << "Could not accept client 1: " << strerror(errno) << endl;
        close(sock);
        return 1;
    }
    cout << "accepted connection 1" << endl;

    int client2 = accept(sock, nullptr, nullptr);
    if(client2 == -1){
        cerr << "Could not accept client 2: " << strerror(errno) << endl;
        close(client1);
        close(sock);
        return 1;
    }
    cout << "accepted connection 2" << endl;

    // сообщаем клиентам роли: 's' - отправляет первым, 'r' - сначала получает
    send(client1, "s", 1, 0);
    send(client2, "r", 1, 0);

    char buffer[1024];
    int from = client1;
    int to = client2;

    while(true){
        ssize_t bytes = recv(from, buffer, sizeof(buffer), 0);
        if (bytes <= 0){
            break;
        }
        cout.write(buffer, bytes);
        cout << endl;

        if (send(to, buffer, bytes, 0) < bytes){
            cerr << "Could not send data: " << strerror(errno) << endl;
            break;
        }
        swap(from, to);
    }

    close(client1);
    close(client2);
    close(sock);
    return 0;
}