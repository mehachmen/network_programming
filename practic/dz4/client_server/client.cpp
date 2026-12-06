#include <iostream>
#include <string>
#include <cstring>
#include <cerrno>
#include <cstdint>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

using namespace std;

int main(){
    cout << "Enter server address [xxx.xxx.xxx.xxx:ppppp]: " << endl;
    string ipFull;
    getline(cin, ipFull);

    const size_t colon = ipFull.find(':');
    if (colon == string::npos){
        cerr << "Wrong address format" << endl;
        return 1;
    }
    string ip = ipFull.substr(0, colon);
    uint16_t port = static_cast<uint16_t>(stoi(ipFull.substr(colon + 1)));

    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == -1){
        cerr << "Could not create socket: " << strerror(errno) << endl;
        return 1;
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    inet_pton(AF_INET, ip.c_str(), &address.sin_addr);

    int rv = connect(sock, reinterpret_cast<sockaddr*>(&address), sizeof(sockaddr_in));
    if (rv == -1){
        cerr << "Could not connect to socket with address " << ipFull << ": " << strerror(errno) << endl;
        close(sock);
        return 1;
    }

    // ждём роль от сервера (придёт, когда подключатся оба клиента)
    char role;
    if (recv(sock, &role, 1, 0) <= 0){
        cerr << "Could not get role from server" << endl;
        close(sock);
        return 1;
    }
    bool myTurn = (role == 's');

    char buffer[1024];
    string line;

    while(true){
        if (myTurn){
            cout << "You: ";
            getline(cin, line);
            if (cin.eof()){
                break;
            }
            if (line.empty()){
                continue;
            }
            ssize_t bytes = send(sock, line.c_str(), line.size(), 0);
            if (bytes < static_cast<ssize_t>(line.size())){
                cerr << "Could not send data: " << line << endl;
                close(sock);
                return 1;
            }
        } else {
            cout << "Waiting for message..." << endl;
            ssize_t bytes = recv(sock, buffer, sizeof(buffer), 0);
            if (bytes <= 0){
                cout << "Connection closed" << endl;
                break;
            }
            cout << "Friend: ";
            cout.write(buffer, bytes);
            cout << endl;
        }
        myTurn = !myTurn;
    }

    close(sock);
    return 0;
}