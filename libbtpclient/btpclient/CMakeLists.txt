
include(FindThreads REQUIRED)


add_library(
  btpclient
    net/ipclient.cpp
    net/udpclient.cpp
    net/tcpclient.cpp
    btpgateway.cpp
    btpclient.cpp
    btpsharding.cpp
    btpglobal.cpp
)

update_ogenc(
  TARGETS btpclient
  WARNINGS -Wnull-dereference
  OFF
)

target_compile_definitions(btpclient PRIVATE -DBOOST_ASIO_NO_DEPRECATED)
wci_targets(btpclient)

# Valgrind 3.24 не поддерживает AVX-512 (EVEX) инструкции, которые -march=native
# подставляет в Release-сборке. Флаг добавляется после него и перекрывает.
if ( NOT MSVC )
  target_compile_options(btpclient PRIVATE -mno-avx512f)
endif()
get_boost(system)

target_include_directories(btpclient PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>")
target_link_libraries(btpclient PUBLIC wrtstat wlog Boost::system Threads::Threads)
