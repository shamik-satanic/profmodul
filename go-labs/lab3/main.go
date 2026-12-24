// Producer и Consumer для Apache Kafka: отправляет сообщения и читает их обратно.
package main

import (
	"context"
	"fmt"
	"log"
	"time"

	"github.com/segmentio/kafka-go"
)

const (
	broker = "localhost:9092"
	topic  = "lab3-topic"
	count  = 5
)

func main() {
	ctx, cancel := context.WithTimeout(context.Background(), 30*time.Second)
	defer cancel()

	// Запоминаем конец топика, чтобы читать только сообщения этого запуска.
	conn, err := kafka.DialLeader(ctx, "tcp", broker, topic, 0)
	if err != nil {
		log.Fatal("connect: ", err)
	}
	offset, err := conn.ReadLastOffset()
	conn.Close()
	if err != nil {
		log.Fatal("offset: ", err)
	}
	fmt.Println("Connected to Kafka:", broker)

	if err := produce(ctx); err != nil {
		log.Fatal("producer: ", err)
	}
	if err := consume(ctx, offset); err != nil {
		log.Fatal("consumer: ", err)
	}
	fmt.Println("Done")
}

func produce(ctx context.Context) error {
	w := &kafka.Writer{
		Addr:         kafka.TCP(broker),
		Topic:        topic,
		RequiredAcks: kafka.RequireAll,
	}
	defer w.Close()

	for i := 1; i <= count; i++ {
		msg := kafka.Message{
			Key:   []byte(fmt.Sprintf("key-%d", i)),
			Value: []byte(fmt.Sprintf("Сообщение №%d", i)),
		}
		if err := w.WriteMessages(ctx, msg); err != nil {
			return err
		}
		fmt.Printf("[Producer] sent: %s\n", msg.Value)
	}
	return nil
}

func consume(ctx context.Context, offset int64) error {
	r := kafka.NewReader(kafka.ReaderConfig{
		Brokers:   []string{broker},
		Topic:     topic,
		Partition: 0, // топик создаётся с одной партицией
		MaxWait:   time.Second,
	})
	defer r.Close()
	if err := r.SetOffset(offset); err != nil {
		return err
	}

	for i := 0; i < count; i++ {
		msg, err := r.ReadMessage(ctx)
		if err != nil {
			return err
		}
		fmt.Printf("[Consumer] received: offset=%d key=%s value=%s\n", msg.Offset, msg.Key, msg.Value)
	}
	return nil
}
