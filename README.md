# Лабораторные по ОС и UNIX

## UNIX

### 1. Скрипт сборки (`unix/lab1`)

Из корня репозитория в Ubuntu или WSL:

```sh
sh unix/lab1/build.sh unix/lab1/hello.c
./unix/lab1/hello
```

Укажите имя результата в отдельном комментарии `// Output: hello`. Скрипт
собирает `.c` через `cc`, а `.cpp`, `.cc` и `.cxx` через `c++` (пакет
`build-essential`). Промежуточные файлы остаются во временном каталоге, а готовый
файл появляется рядом с исходником. Для остановки сборки нажмите `Ctrl+C`.

Коды завершения: `0` — успех, `2` — неверный исходник, `3` — неверный `Output`,
`4` — ошибка создания временного каталога, `5` — ошибка компилятора, `6` — ошибка
переноса результата, `7` — ошибка очистки. При прерывании код равен `128 + номер сигнала`.

## ОС

### 1. Мониторы

Поставщик отправляет пять событий с интервалом в секунду. Потребитель получает их через монитор.

```sh
g++ -std=c++17 -pthread lab1/main.cpp -o monitor.exe
./monitor.exe
```

### 2. TCP и сигналы (Linux / WSL)

```sh
g++ -std=c++17 lab2/main.cpp -o lab2/server
./lab2/server
```

Сервер слушает `127.0.0.1:8080`. В другом терминале отправьте `kill -HUP PID`, подставив PID из вывода сервера.

### 3. Модуль ядра Linux

Нужны заголовки запущенного ядра Linux. `/proc/tsulab` показывает время работы системы в секундах.

```sh
make -C lab3
sudo insmod lab3/tsulab.ko
cat /proc/tsulab
sudo rmmod tsulab
sudo dmesg | grep -F 'Tomsk State University' | tail -n 2
```

### 4. Очередь работ ядра Linux

Модуль ставит в очередь шесть работ. При выгрузке очередь дорабатывает до конца.

```sh
make -C lab4
sudo insmod lab4/tsulab_workqueue.ko
sudo rmmod tsulab_workqueue
sudo dmesg | grep -F 'tsulab_workqueue:'
```
