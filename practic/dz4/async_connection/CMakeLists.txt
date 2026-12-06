# Подпроект, представляющий чат между несколькими клиентами с обработкой подключений в потоках
project(async_connection)

# Подключаем поддержку потоков (на старых версиях Linux без нее std::thread не работает)
find_package(Threads REQUIRED)

add_executable(async_server
    server.cpp
)
target_link_libraries(async_server PRIVATE Threads::Threads)

add_executable(async_client
    client.cpp
)
target_link_libraries(async_client PRIVATE Threads::Threads)

