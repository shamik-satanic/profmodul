// Параллельная обработка чисел из файла четырьмя goroutine.
package main

import (
	"bufio"
	"fmt"
	"os"
	"strconv"
	"sync"
	"time"
)

const (
	fileName = "numbers.txt"
	a        = 5
	line     = "----------------------------------------"
	dline    = "========================================"
)

// FileReader последовательно и потокобезопасно читает целые числа из файла.
type FileReader struct {
	mu      sync.Mutex
	file    *os.File
	scanner *bufio.Scanner
	err     error
}

func NewFileReader(path string) (*FileReader, error) {
	f, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	s := bufio.NewScanner(f)
	s.Split(bufio.ScanWords)
	return &FileReader{file: f, scanner: s}, nil
}

// Next возвращает следующее число и true, либо 0 и false в конце файла или при ошибке.
func (fr *FileReader) Next() (int, bool) {
	fr.mu.Lock()
	defer fr.mu.Unlock()

	if fr.err != nil || !fr.scanner.Scan() {
		if fr.err == nil {
			fr.err = fr.scanner.Err()
		}
		return 0, false
	}
	n, err := strconv.Atoi(fr.scanner.Text())
	if err != nil {
		fr.err = err
		return 0, false
	}
	return n, true
}

// Err возвращает ошибку чтения, если она была.
func (fr *FileReader) Err() error {
	fr.mu.Lock()
	defer fr.mu.Unlock()
	return fr.err
}

func (fr *FileReader) Close() error { return fr.file.Close() }

func isPrime(n int) bool {
	if n < 2 {
		return false
	}
	for d := 2; d*d <= n; d++ {
		if n%d == 0 {
			return false
		}
	}
	return true
}

// Strategy1 — следующее простое число.
func Strategy1(str int, a int) int {
	if str <= a {
		return -1
	}
	n := str + 1
	for !isPrime(n) {
		n++
	}
	return n
}

// Strategy2 — делится ли str на a.
func Strategy2(str int, a int) int {
	if a != 0 && str%a == 0 {
		return 1
	}
	return 0
}

// Strategy3 — следующее число Фибоначчи.
func Strategy3(str int, a int) int {
	if str <= a {
		return -1
	}
	x, y := 0, 1
	for x <= str {
		x, y = y, x+y
	}
	return x
}

// Strategy4 — может ли str быть гипотенузой пифагоровой тройки.
func Strategy4(str int, a int) (int, string) {
	for x := 1; x < str; x++ {
		for y := x; y < str; y++ {
			if x*x+y*y == str*str {
				return 1, fmt.Sprintf("%d² + %d² = %d²", x, y, str)
			}
		}
	}
	return 0, fmt.Sprintf("%d не является гипотенузой", str)
}

func main() {
	strategies := []func(int) string{
		func(n int) string { return strconv.Itoa(Strategy1(n, a)) },
		func(n int) string { return strconv.Itoa(Strategy2(n, a)) },
		func(n int) string { return strconv.Itoa(Strategy3(n, a)) },
		func(n int) string { _, s := Strategy4(n, a); return s },
	}

	// У каждой goroutine свой FileReader: так каждая стратегия обрабатывает все числа.
	readers := make([]*FileReader, len(strategies))
	for i := range readers {
		r, err := NewFileReader(fileName)
		if err != nil {
			fmt.Println("Error:", err)
			os.Exit(1)
		}
		defer r.Close()
		readers[i] = r
	}

	// Предварительный подсчёт чисел (и проверка файла).
	counter, err := NewFileReader(fileName)
	if err != nil {
		fmt.Println("Error:", err)
		os.Exit(1)
	}
	defer counter.Close()
	total := 0
	for _, ok := counter.Next(); ok; _, ok = counter.Next() {
		total++
	}
	if err := counter.Err(); err != nil {
		fmt.Println("Error:", err)
		return
	}

	fmt.Printf("%s\nPARALLEL FILE PROCESSING\n%s\n", dline, dline)
	fmt.Printf("Input file:\n%s\nКоличество чисел:\n%d\n", fileName, total)
	fmt.Printf("Количество стратегий:\n%d\nКоличество goroutine:\n%d\nПараметр a:\n%d\n", len(strategies), len(strategies), a)
	fmt.Printf("%s\nINITIALIZATION\n%s\n", line, line)
	fmt.Printf("FileReader initialized successfully.\nFile: %s\nStrategies:\n", fileName)
	for i, desc := range []string{
		"поиск следующего простого числа",
		"проверка делимости на a",
		"поиск следующего числа Фибоначчи",
		"поиск пифагоровой тройки",
	} {
		fmt.Printf("Goroutine %d:\nStrategy %d - %s\n", i+1, i+1, desc)
	}
	fmt.Printf("%s\nSTART PROCESSING\n%s\n", line, line)

	processed := make([]int, len(strategies)) // каждая goroutine пишет только в свой элемент
	var wg sync.WaitGroup
	start := time.Now()

	for i, strategy := range strategies {
		wg.Add(1)
		go func() {
			defer wg.Done()
			for n, ok := readers[i].Next(); ok; n, ok = readers[i].Next() {
				fmt.Printf("[Strategy %d] число %d -> %s\n", i+1, n, strategy(n))
				processed[i]++
			}
		}()
	}
	wg.Wait()
	elapsed := time.Since(start)

	for _, r := range readers {
		if err := r.Err(); err != nil {
			fmt.Println("Read error:", err)
			return
		}
	}

	fmt.Printf("%s\nSTATISTICS\n%s\n", line, line)
	operations := 0
	for i, count := range processed {
		fmt.Printf("Strategy %d processed: %d numbers\n", i+1, count)
		operations += count
	}
	fmt.Printf("Total numbers processed: %d\nTotal operations: %d\n", total, operations)
	fmt.Printf("%s\nPERFORMANCE\n%s\n", line, line)
	fmt.Printf("Execution time:\n%.3f ms\n", float64(elapsed.Microseconds())/1000)
	fmt.Printf("All goroutines completed successfully.\n%s\nPROGRAM FINISHED\n%s\n", dline, dline)
}
