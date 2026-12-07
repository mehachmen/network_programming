# Подпроект: система заявок в техподдержку (сериализация данных)
project(tickets)

add_executable(ticket_server
    server.cpp
)
target_link_libraries(ticket_server PRIVATE tcpnet)

add_executable(ticket_client
    client.cpp
)
target_link_libraries(ticket_client PRIVATE tcpnet)
