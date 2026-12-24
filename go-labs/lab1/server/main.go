// Сервер: принимает изображение по TCP, размывает и возвращает клиенту.
//
// Протокол:
//
//	запрос: [uint32 длина имени][имя][uint64 размер][байты изображения]
//	ответ:  [uint8 статус][uint64 размер][изображение или текст ошибки]
package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"flag"
	"fmt"
	"image"
	"image/draw"
	"image/jpeg"
	"image/png"
	"io"
	"net"
	"path/filepath"
	"time"
)

const (
	maxNameLen = 255
	maxSize    = 20 << 20   // 20 МБ
	maxPixels  = 40_000_000 // защита от слишком больших картинок
)

func main() {
	port := flag.Int("port", 8080, "порт сервера")
	radius := flag.Int("radius", 5, "радиус размытия")
	flag.Parse()
	if *radius < 1 || *radius > 100 {
		fmt.Println("radius must be from 1 to 100")
		return
	}

	ln, err := net.Listen("tcp", fmt.Sprintf(":%d", *port))
	if err != nil {
		fmt.Println("Listen error:", err)
		return
	}
	defer ln.Close()
	fmt.Println("Server started on port", *port)

	for {
		conn, err := ln.Accept()
		if err != nil {
			fmt.Println("Accept error:", err)
			time.Sleep(100 * time.Millisecond)
			continue
		}
		go handle(conn, *radius) // каждый клиент в своей goroutine
	}
}

func handle(conn net.Conn, radius int) {
	defer conn.Close()
	conn.SetDeadline(time.Now().Add(60 * time.Second))

	host, _, _ := net.SplitHostPort(conn.RemoteAddr().String())
	fmt.Println("Client connected:", host)

	name, data, err := readRequest(conn)
	if err != nil {
		fmt.Println("Read error:", err)
		sendResponse(conn, 1, []byte(err.Error()))
		return
	}
	fmt.Println("Received:", name)
	fmt.Println("Processing...")

	result, err := blurImage(data, radius)
	if err != nil {
		fmt.Println("Processing error:", err)
		sendResponse(conn, 1, []byte(err.Error()))
		return
	}
	if err := sendResponse(conn, 0, result); err != nil {
		fmt.Println("Send error:", err)
		return
	}
	fmt.Println("Result sent: blurred_" + name)
}

func readRequest(r io.Reader) (string, []byte, error) {
	var nameLen uint32
	if err := binary.Read(r, binary.BigEndian, &nameLen); err != nil {
		return "", nil, err
	}
	if nameLen == 0 || nameLen > maxNameLen {
		return "", nil, errors.New("invalid file name length")
	}
	name := make([]byte, nameLen)
	if _, err := io.ReadFull(r, name); err != nil {
		return "", nil, err
	}
	var size uint64
	if err := binary.Read(r, binary.BigEndian, &size); err != nil {
		return "", nil, err
	}
	if size == 0 || size > maxSize {
		return "", nil, errors.New("invalid file size")
	}
	data := make([]byte, size)
	if _, err := io.ReadFull(r, data); err != nil {
		return "", nil, err
	}
	return filepath.Base(string(name)), data, nil
}

func sendResponse(w io.Writer, status uint8, data []byte) error {
	if err := binary.Write(w, binary.BigEndian, status); err != nil {
		return err
	}
	if err := binary.Write(w, binary.BigEndian, uint64(len(data))); err != nil {
		return err
	}
	_, err := w.Write(data)
	return err
}

// blurImage декодирует JPEG/PNG, размывает и кодирует в том же формате.
func blurImage(data []byte, radius int) ([]byte, error) {
	cfg, _, err := image.DecodeConfig(bytes.NewReader(data))
	if err != nil {
		return nil, fmt.Errorf("unsupported image: %w", err)
	}
	if int64(cfg.Width)*int64(cfg.Height) > maxPixels {
		return nil, errors.New("image is too large")
	}
	img, format, err := image.Decode(bytes.NewReader(data))
	if err != nil {
		return nil, fmt.Errorf("decode: %w", err)
	}

	b := img.Bounds()
	src := image.NewRGBA(image.Rect(0, 0, b.Dx(), b.Dy()))
	draw.Draw(src, src.Bounds(), img, b.Min, draw.Src)

	// Box blur в два прохода: сначала по горизонтали, затем по вертикали.
	out := boxPass(boxPass(src, radius, 1, 0), radius, 0, 1)

	var buf bytes.Buffer
	if format == "png" {
		err = png.Encode(&buf, out)
	} else {
		err = jpeg.Encode(&buf, out, &jpeg.Options{Quality: 90})
	}
	return buf.Bytes(), err
}

// boxPass заменяет каждый пиксель средним по соседям вдоль направления (dx, dy).
func boxPass(src *image.RGBA, radius, dx, dy int) *image.RGBA {
	w, h := src.Rect.Dx(), src.Rect.Dy()
	dst := image.NewRGBA(src.Rect)
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			var sum [4]int
			n := 0
			for k := -radius; k <= radius; k++ {
				px, py := x+k*dx, y+k*dy
				if px < 0 || py < 0 || px >= w || py >= h {
					continue
				}
				i := src.PixOffset(px, py)
				for c := 0; c < 4; c++ {
					sum[c] += int(src.Pix[i+c])
				}
				n++
			}
			i := dst.PixOffset(x, y)
			for c := 0; c < 4; c++ {
				dst.Pix[i+c] = uint8(sum[c] / n)
			}
		}
	}
	return dst
}
