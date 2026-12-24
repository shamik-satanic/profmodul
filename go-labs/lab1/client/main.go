// Клиент: отправляет изображение на сервер и сохраняет результат.
package main

import (
	"encoding/binary"
	"flag"
	"fmt"
	"io"
	"net"
	"os"
	"path/filepath"
	"time"
)

func main() {
	addr := flag.String("addr", "127.0.0.1:8080", "адрес сервера")
	flag.Parse()
	if flag.NArg() != 1 {
		fmt.Println("Usage: go run ./client [-addr host:port] photo.jpg")
		os.Exit(1)
	}
	if err := run(*addr, flag.Arg(0)); err != nil {
		fmt.Println("Error:", err)
		os.Exit(1)
	}
}

func run(addr, path string) error {
	data, err := os.ReadFile(path)
	if err != nil {
		return err
	}
	name := filepath.Base(path)

	conn, err := net.DialTimeout("tcp", addr, 5*time.Second)
	if err != nil {
		return err
	}
	defer conn.Close()
	conn.SetDeadline(time.Now().Add(60 * time.Second))
	fmt.Println("Connected to server")

	// Отправка: длина имени, имя, размер, данные.
	for _, v := range []any{uint32(len(name)), []byte(name), uint64(len(data)), data} {
		if err := binary.Write(conn, binary.BigEndian, v); err != nil {
			return fmt.Errorf("send: %w", err)
		}
	}
	fmt.Println("File sent:", name)

	// Приём: статус, размер, данные.
	var status uint8
	var size uint64
	if err := binary.Read(conn, binary.BigEndian, &status); err != nil {
		return err
	}
	if err := binary.Read(conn, binary.BigEndian, &size); err != nil {
		return err
	}
	if size > 200<<20 {
		return fmt.Errorf("response is too large")
	}
	result := make([]byte, size)
	if _, err := io.ReadFull(conn, result); err != nil {
		return err
	}
	if status != 0 {
		return fmt.Errorf("server: %s", result)
	}
	fmt.Println("Result received")

	out := "blurred_" + name
	if err := os.WriteFile(out, result, 0o644); err != nil {
		return err
	}
	fmt.Println("Saved:", out)
	return nil
}
