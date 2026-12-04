
add_executable(
  test_btpclient
    test_btpclient.cpp
    udpclient_suite.cpp
    pushout_suite.cpp
    sharding_suite.cpp
)

add_executable(
  memtest
  memtest.cpp
)

target_link_libraries(test_btpclient PUBLIC btpclient fas::testing)
target_link_libraries(memtest PUBLIC btpclient)

add_dependencies(memtest btpclient)
wci_test(TARGET test_btpclient)

# Release-сборка использует -march=native, и компилятор генерирует AVX-512 (EVEX)
# инструкции, которые Valgrind 3.24 не умеет разбирать. Отключаем их для теста,
# чтобы memcheck мог отработать; флаг идёт после -march=native и перекрывает его.
if ( NOT MSVC )
  target_compile_options(test_btpclient PRIVATE -mno-avx512f)
endif()


add_executable(confgen confgen.cpp)
target_link_libraries(confgen PRIVATE btpclient wjson)

wci_utils(confgen memtest)
