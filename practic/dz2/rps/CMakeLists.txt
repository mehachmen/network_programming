# Подпроект: игра "Камень-ножницы-бумага" для двух игроков по сети
project(rps)

add_executable(rps_server
    server.cpp
)
target_link_libraries(rps_server PRIVATE tcpnet)

add_executable(rps_client
    client.cpp
)
target_link_libraries(rps_client PRIVATE tcpnet)
