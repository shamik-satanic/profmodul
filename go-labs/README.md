# Лабораторные по сетевому системному инжинирингу

Нужен Go 1.22+. Для лабы 3 — ещё Docker.

## Лаба 1: размытие изображения по TCP
Терминал 1:

    cd lab1
    go run ./server

Терминал 2 (положите photo.jpg в папку lab1):

    cd lab1
    go run ./client photo.jpg

Результат: `blurred_photo.jpg`. Сила размытия: `go run ./server -radius 10`. Поддерживаются JPEG и PNG.

## Лаба 2: параллельная обработка

    cd lab2
    go run .

## Лаба 3: Kafka

    cd lab3
    docker compose up -d
    # подождите 10–20 секунд
    docker exec kafka /opt/kafka/bin/kafka-topics.sh --bootstrap-server localhost:9092 --create --topic lab3-topic --partitions 1 --replication-factor 1
    go mod tidy
    go run .

Остановить: `docker compose down`
