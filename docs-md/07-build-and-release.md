# 7. Сборка, тесты и выпуск


## Структура репозитория

| Путь | Назначение |
| ---- | ---------- |
| `extension/` | код PHP-расширения (`main.cpp`, `phpbtp-client.cpp`), `Makefile` сборки `.so`, `Makefile-install` (цель `install` для архива), ini- и conf-файлы, примеры PHP-скриптов |
| `libbtpclient/btpclient/` | библиотека `btpclient`: шардирование, клиент, TCP/UDP-транспорт, разбор конфигурации |
| `libbtpclient/tests/` | модульные тесты (`test_btpclient`) и утилиты (`confgen`, `memtest`) |
| `external/cmake-ci` | общая система сборки и CI-скрипты (подмодуль) |
| `external/wrtstat` | агрегатор и упаковщик метрик (подмодуль) |
| `external/wlog` | логирование (подмодуль) |
| `cmake/`, `config/` | подключение cmake-ci, генерация `version.yml` |
| `.ci/`, `.gitlab-ci.yml`, `wamba-ci.yml`, `version.yml` | настройки CI и версия релиза |
| `tests/` | примеры конфигурации и PHP-скриптов для ручных проверок |
| `Dockerfile.build` | сборка проекта в контейнере |

Репозиторий использует подмодули, поэтому клонируйте его с `--recurse-submodules` (или после клонирования выполните
`git submodule update --init --recursive`).

## Что делает сборка

1. CMake настраивает проект и подмодули (`wrtstat`, `wlog`, `cmake-ci`).
2. Если подходящего Boost нет в системе, `get_boost.sh` скачивает и собирает его в `build/boost` (версия по умолчанию
   1.87.0; управляется переменной `BOOST_MIN_VER`; отключается `WCI_FETCH_LIBS=OFF`).
3. Клонируется и собирается PHP-CPP (в `build/PHP-CPP`, нужен доступ к GitHub и `php-config` от пакета `php-dev`).
4. Собираются статические библиотеки `libbtpclient.a`, `libwrtstat.a`, `libwlog.a` (в `build/archive/`).
5. Из `extension/` собирается `phpbtp-client.so`: расширение линкуется статически со всеми библиотеками.
6. Артефакты копируются в `build/bin/`: `phpbtp-client.so`, `phpbtp-client.ini`, `phpbtp-client.conf`, `test.php`,
   `Makefile` (из `Makefile-install`).

Сборка расширения выполняется для PHP, чей `php-config` найден в `PATH`: чтобы собрать под другую версию, поставьте
соответствующий `php-dev` и укажите нужный `php-config` в `PATH`.

## Цели `make`

| Команда | Действие |
| ------- | -------- |
| `make` / `make release` | сборка Release (цель по умолчанию) |
| `make static` / `make shared` | то же со статическими / динамическими библиотеками |
| `make tests` | сборка с тестами и запуск `ctest` (модульные тесты и проверка под `valgrind`) |
| `make debug` | сборка Debug с расширенными предупреждениями и тестами |
| `make paranoid` / `make paranoid-tests` | сборка с максимальным уровнем предупреждений (и тестами) |
| `make coverage` / `make coverage-report` | сборка с покрытием, запуск тестов, отчёт (HTML в `docs/html/cov-report`) |
| `make cppcheck` | статический анализ |
| `make doc` | генерация документации Doxygen |
| `make init` | только настройка CMake без скачивания библиотек (`WCI_FETCH_LIBS=OFF`) |
| `make update` / `make upgrade` | обновление подмодулей и системы сборки (скрипты cmake-ci) |
| `make clean` | очистка |
| `make install` | установка заголовков и библиотек зависимостей (**не** расширения PHP) |
| `make docker-build` / `docker-run` / `docker-rm` | сборка проекта в контейнере |

Полезные переменные:

| Переменная | Назначение |
| ---------- | ---------- |
| `ARGS` | аргументы сборки, например `make release ARGS=-j4` (по умолчанию `-j$(nproc)`) |
| `CXX_STANDARD` | стандарт C++ (по умолчанию 20; в деплойных сборках CI используется 17) |
| `CMAKE_BUILD_TYPE` | `Release`, `RelWithDebInfo`, `Debug` |
| `BOOST_MIN_VER`, `BOOST_ROOT` | версия Boost и путь к уже установленному Boost |
| `WCI_FETCH_LIBS` | `ON`/`OFF` — скачивать ли недостающие библиотеки |
| `BUILD_TESTING` | собирать ли тесты (включается целью `make tests`) |
| `NO_MEMCHECK` | `ON` — не добавлять тесты под `valgrind` (переменная окружения или `-D`) |

Расширение собирается в Release-режиме, если не указано иное.

### Оптимизация под процессор

В режимах `Release` и `RelWithDebInfo` библиотеки собираются с `-march=native`: код оптимизируется под процессор
**сборочной машины**. Собранный на новом процессоре артефакт может не запуститься на более старых серверах
(`Illegal instruction`). Собирайте на машине, процессор которой не новее целевых серверов, либо проверяйте
артефакт на целевом оборудовании. Для библиотеки и тестов расширенный набор AVX-512 отключён.

## Тесты

```bash
make tests
```

* `test_btpclient` — модульные тесты (файл `build/bin/tests/test_btpclient`);
* `test_btpclient-memcheck` — тот же набор под `valgrind --leak-check=full` (нужен установленный `valgrind`;
  отключается `NO_MEMCHECK=ON`);
* утилиты `build/bin/utils/confgen` (печать конфигурации со значениями по умолчанию) и `build/bin/utils/memtest`
  (контроль использования памяти).

Сквозную проверку с реальным расширением выполняйте по описанию в
[разделе установки](02-installation.md#проверка-установки) с локальным приёмником.

## Версии и выпуск

* Версия задаётся в корневом `CMakeLists.txt`: `project(phpbtp-client VERSION "x.y.z")`.
* При конфигурации CMake `cmake/version.cmake` генерирует по ней [`version.yml`](../version.yml) с переменными
  `RELEASE_TAG` (`x.y.z`) и `RELEASE_BRANCH` (`release-x.y`), которые использует CI. Файл попадает в репозиторий:
  после изменения версии запустите сборку (или `make init`) и закоммитьте изменённый `version.yml`.
* У `libbtpclient/CMakeLists.txt` собственная версия библиотеки; она не используется для расширения и обновляется
  отдельно.
* В `php --ri phpbtp-client` отображается внутренняя версия API расширения (`1.2`, задана в `extension/main.cpp`),
  которая не связана с версией релиза.

## CI и артефакты

Конфигурация — `.gitlab-ci.yml` и файлы в `.ci/`. Основные моменты:

* Ветки: `wip-devel` → `devel` → `pre-release` → `master`. Коммит в `wip-devel` с пометкой `<<push` в сообщении
  автоматически отправляется в `devel`; без пометки создаётся запрос на слияние.
* Для каждой ветки CI собирает деплойный артефакт: `wip-devel` — `Debug`, `devel` и `pre-release` — `RelWithDebInfo`,
  `master` — `Release` (компилятор g++, стандарт C++17). Архив выкладывается на сборочный сервер в `/monamour/`
  и называется `phpbtp-client-<ветка>.tar.gz` (см. [Установку](02-installation.md#вариант-a-установка-из-готового-архива)).
  Включается переменной `MAKE_ASSEMBLY` в `wamba-ci.yml`.
* При успешной сборке `master` проект может публиковаться на GitHub (`PUSH_TO_GITHUB`).
* Тесты, отчёт о покрытии и проверки предупреждений выполняются в соответствующих этапах CI;
  глобальные переключатели находятся в `.ci/settings.yml`.

## Документация исходного кода

Doxygen-документация и отчёт о покрытии публикуются на GitHub Pages:
[doxygen](https://mambaru.github.io/phpbtp-client/index.html),
[coverage](https://mambaru.github.io/phpbtp-client/cov-report/index.html). Локально — `make doc` и
`make coverage-report`.
