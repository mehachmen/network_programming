# Подпроект, представляющий простое взаимодействие "один клиент - сервер"
project(client_server)

add_executable(server
    server.cpp
)
target_link_libraries(server PRIVATE tcpnet)

add_executable(client
    client.cpp
)
target_link_libraries(client PRIVATE tcpnet)
