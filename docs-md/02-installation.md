# 2. Установка

## Требования

**Для запуска собранного расширения:**

* Linux x86-64 (собранный артефакт зависит только от `libstdc++`, `libgcc_s`, `libc`, `libm`);
* PHP 7 или 8, CLI и/или php-fpm. Расширение собирается под конкретную ветку PHP (ABI, NTS/ZTS), поэтому
  для каждой ветки (8.3, 8.4 и т. д.) нужна своя сборка. Проверялось на PHP 8.3 и 8.4 (NTS);
* доступный btpd (в типовой схеме — локальный, `127.0.0.1:38000`).

**Для сборки из исходников** (см. также [раздел 7](07-build-and-release.md)):

* `g++`, `cmake` (≥ 3.10), `make`, `git`, `wget`;
* пакет разработки PHP (`php-dev`, например `php8.3-dev`), из него берётся `php-config`;
* доступ в интернет: при сборке клонируется PHP-CPP с GitHub и, если нужной версии нет в системе, скачивается
  и собирается Boost (по умолчанию 1.87.0);
* `valgrind` — только для запуска тестов (`make tests`).

## Вариант A. Установка из готового архива

CI собирает архивы для каждой ветки репозитория и кладёт их на сборочный сервер в каталог
`/monamour/phpbtp-client/` (хост — `repobuild4`):

| Архив | Содержимое |
| ----- | ---------- |
| `phpbtp-client-release.tar.gz` | текущий релиз (ветка `master`, сборка `Release`) |
| `phpbtp-client-pre-release.tar.gz` | предрелизная версия (`RelWithDebInfo`) |
| `phpbtp-client-devel.tar.gz` | рабочая версия для отладки (`RelWithDebInfo`) |
| `phpbtp-client-wip.tar.gz` | версия в разработке (`Debug`) |

В боевой среде используйте только `release`.

```bash
scp repobuild4:/monamour/phpbtp-client/phpbtp-client-release.tar.gz .
tar -xvf phpbtp-client-release.tar.gz
```

В архиве находятся:

| Файл | Назначение |
| ---- | ---------- |
| `phpbtp-client.so` | собранное расширение |
| `phpbtp-client.ini` | ini-файл PHP: `extension=phpbtp-client.so` |
| `phpbtp-client.conf` | пример JSON-конфигурации (TCP на `127.0.0.1:38000`) |
| `test.php` | проверочный скрипт |
| `Makefile` | цель `install` |

### Установка через `make install`

```bash
sudo make install
```

Цель `install` выполняет:

1. копирование `phpbtp-client.so` в каталог расширений, который выдаёт `php-config --extension-dir`;
2. копирование `phpbtp-client.ini` и `phpbtp-client.conf` в `/etc/php7/conf.d` **и** `/etc/php8/conf.d`.

Ограничения:

* каталоги `/etc/php7/conf.d` и `/etc/php8/conf.d` должны существовать, иначе `make` остановится на первой
  ошибке копирования (`.so` к этому моменту уже скопирован). На дистрибутивах с другой раскладкой (Debian/Ubuntu
  используют `/etc/php/<версия>/...`) устанавливайте вручную, как показано ниже;
* используется `php-config` из `PATH`. Если на сервере несколько версий PHP, скопируйте файлы вручную в каталог
  нужной версии.

### Ручная установка (Debian/Ubuntu)

Пути зависят от сборки PHP; проверьте их командами `php-config --extension-dir` и `php --ini`.

```bash
# 1. Библиотека расширения (каталог нужной версии PHP)
sudo install -m 0644 phpbtp-client.so "$(php-config --extension-dir)/"

# 2. Конфигурация расширения — отдельный каталог, доступный пользователю php-fpm
sudo install -d -m 0755 /etc/phpbtp-client
sudo install -m 0644 phpbtp-client.conf /etc/phpbtp-client/phpbtp-client.conf

# 3. ini-файл PHP: подключение модуля
sudo install -m 0644 phpbtp-client.ini /etc/php/8.3/mods-available/phpbtp-client.ini
sudo phpenmod -v 8.3 -s ALL phpbtp-client        # fpm и cli
```

Без `phpenmod` достаточно положить `phpbtp-client.ini` в `conf.d` нужного SAPI
(например, `/etc/php/8.3/fpm/conf.d/20-phpbtp-client.ini`). У CLI и php-fpm **раздельные** наборы ini-файлов:
проверяйте и включайте модуль для того SAPI, в котором работает приложение.

Файл `phpbtp-client.conf` PHP сам не читает (он не `.ini`). Путь к нему приложение передаёт в `btp_configure`
(см. [PHP API](04-php-api.md)). Файл должен быть доступен для чтения пользователю, от которого работает php-fpm.

## Вариант B. Сборка из исходников

```bash
git clone --recurse-submodules <адрес репозитория> phpbtp-client
cd phpbtp-client
make release
```

Результат сборки — каталог `build/bin/` (те же файлы, что в архиве: `phpbtp-client.so`, `phpbtp-client.ini`,
`phpbtp-client.conf`, `test.php`, `Makefile`). Дальнейшая установка — как в варианте A.

Подробности про цели `make`, переменные сборки и CI — в [разделе 7](07-build-and-release.md).

> Цель `make install` в корне репозитория устанавливает только заголовки и статические библиотеки
> зависимостей (`wlog`, `wrtstat`, `wjson`, `faslib`) и **не устанавливает PHP-расширение**. Для установки
> расширения используйте `make install` из `build/bin` (или архива) либо ручное копирование.

## Проверка установки

### 1. Модуль загружен

```bash
php --ri phpbtp-client
```

Ожидаемый результат:

```text
phpbtp-client

Version => 1.2
```

Для php-fpm проверяйте тем бинарником, который его запускает (имя зависит от дистрибутива):

```bash
php-fpm8.3 -m | grep phpbtp-client
```

Сообщение `Extension 'phpbtp-client' not present` означает, что модуль не загружен: проверьте ini-файл,
каталог расширений и версию PHP (см. [Диагностику](06-troubleshooting.md)).

### 2. Сквозная проверка с проверочным скриптом

Если локального btpd нет, подойдёт простой приёмник на Python (слушает порт и печатает принятые строки):

```python
# mock_btpd.py: python3 mock_btpd.py
import socket
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("127.0.0.1", 38000)); s.listen()
while True:
    c, addr = s.accept(); print("connected", addr, flush=True)
    buf = b""
    while True:
        d = c.recv(65536)
        if not d: break
        buf += d
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1); print(line.decode()[:150], "...", flush=True)
```

В другом терминале, в каталоге с `phpbtp-client.conf` и `test.php`:

```bash
php test.php
```

Ожидаемый вывод скрипта (первые две строки — сообщения расширения о подключении к btpd):

```text
BTP MESSAGE tcpclient::reconnect: connected to 127.0.0.1:38000
BTP MESSAGE tcpclient::reconnect: connected to 127.0.0.1:38000
id=1
id=1
count=2
```

Приёмник покажет два соединения (одно для `time_client`, другое для `size_client`) и строки вида:

```text
{"method":"multi_push","params":["~~",[],[["service~~phpservice1~~phpserver1~~add_time1",0,0,1,0,0,0,0,0,0,0,0 ...
```

> На PHP 8.1+ `test.php` печатает `Deprecated: Implicit conversion from float 0.1 to int ...`. Это замечание
> к самому тестовому скрипту (`sleep(0.1)`), на работу расширения оно не влияет.

Метрики из `test.php` в btpd приходят под именами `phpscript1`, `phpservice1`, `phpserver1` и т. д.

## Применение изменений

Новая версия `.so` и новый конфигурационный файл подхватываются только **новыми процессами PHP**:

```bash
sudo systemctl reload php8.3-fpm      # плавный перезапуск воркеров (имя юнита зависит от дистрибутива)
```

При штатном завершении воркера расширение отправляет накопленные метрики, поэтому `reload` не приводит к потере
данных. Подробнее — в разделе [Эксплуатация](05-operations.md#изменение-конфигурации).

## Обновление

1. Установите новый `phpbtp-client.so` (сохраните предыдущий файл для отката).
2. При необходимости обновите `phpbtp-client.conf`: набор параметров в разных версиях может отличаться, а разбор
   конфигурации **строгий** (неизвестный ключ приводит к PHP Fatal error, см. [Конфигурацию](03-configuration.md)).
3. Выполните `reload` php-fpm.
4. Убедитесь, что в логах нет сообщений `BTP ERROR`/`Fatal error` и метрики приходят (см. [Диагностику](06-troubleshooting.md)).

При обновлении минорной версии PHP (например, 8.3 → 8.4) расширение нужно пересобрать под новую версию.

## Откат

Верните предыдущий `phpbtp-client.so` (и конфигурацию) и выполните `reload` php-fpm.

## Временное отключение и удаление

| Задача | Действие |
| ------ | -------- |
| Отключить сбор метрик, не трогая приложение | в конфигурации `"suspend": true`, затем `reload` |
| Не загружать модуль | `sudo phpdismod -v 8.3 -s ALL phpbtp-client` (или удалить ini-файл), затем `reload` |
| Удалить полностью | удалить `.so`, ini- и conf-файлы |

Если модуль не загружен, а приложение вызывает `btp_*`, PHP завершится с `Call to undefined function`. Приложение
должно либо проверять `function_exists('btp_configure')`, либо работать только на серверах с установленным модулем.

## Контейнеры

Готового эксплуатационного образа в репозитории нет. Для контейнеров положите `phpbtp-client.so`, ini-файл и
конфигурацию в образ PHP той же ветки, для которой собрано расширение, и направьте `addr` на доступный из контейнера
btpd. `Dockerfile.build` предназначен для сборки проекта в контейнере (`make docker-build`) и расширение не
устанавливает.
