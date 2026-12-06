# Библиотека с ООП-обертками над сокетами Беркли.
# Заголовки (tcp_socket.hpp, tcp_client.hpp, tcp_server.hpp) лежат в include/.
# Для динамической библиотеки замените STATIC на SHARED (на Windows для DLL
# потребуется еще экспорт символов).
add_library(tcpnet STATIC
    tcp_socket.cpp
)

target_include_directories(tcpnet PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)

if (WIN32)
    target_link_libraries(tcpnet PUBLIC ws2_32)
endif()
