#include <stdio.h>      // Функции ввода-вывода: printf, fopen, fprintf
#include <stdlib.h>     // malloc, calloc, free, exit
#include <immintrin.h>  // __rdtsc() — чтение тактового счетчика CPU
#include <inttypes.h>   // uint64_t и другие типы фиксированной ширины
#include <limits.h>     // ULLONG_MAX — максимальное значение для uint64_t


// Размер массива: 100 млн * 2 = 200 млн элементов (~800 МБ при int=4B)
const int N = 100000000 * 2;

// Сколько раз повторять измерение, чтобы выбрать минимальное время
const int COUNT = 10;


/*
 * Функция tacts() измеряет среднее количество тактов CPU
 * на одну зависимую память-операцию (pointer chasing).
 */
uint64_t tacts(int *arr) {
    uint64_t start, end, min_time = ULLONG_MAX;

    // Повторяем измерение COUNT раз
    for(int j = 0; j < COUNT; j++) {

        // Читаем TSC — число тактов процессора
        start = __rdtsc();

        volatile int k = 0;  // volatile = запретить оптимизации

        // Pointer chasing: k = arr[k]
        // Это измеряет чистую latency, потому что каждое
        // обращение зависит от предыдущего
        for(int i = 0; i < N; i++) {
            k = arr[k];
        }

        // Читаем TSC после измерения
        end = __rdtsc();

        // Запоминаем минимальное время
        if(min_time > end - start) {
            min_time = end - start;
        }
    }

    // Возвращаем среднее число тактов на одно обращение
    return min_time / N;
}


/*
 * Функция создаёт pointer-chasing цепочку,
 * разбитую на несколько разнесённых фрагментов.
 *
 * fragments — сколько фрагментов массива использовать
 * offset    — расстояние между фрагментами (в элементах)
 * size      — размер одного фрагмента (в элементах)
 */
void fill_array(int *arr, int fragments, int offset, int size) {

    // Идём по элементам внутри одного фрагмента
    for(int i = 0; i < size; i++) {

        // Связываем элемент i фрагмента j-1 с элементом i фрагмента j
        for(int j = 1; j < fragments; j++) {
            arr[i + (j - 1) * offset] = i + j * offset;
        }

        // Последний фрагмент указывает на следующий i в первом фрагменте
        arr[i + (fragments - 1) * offset] = i + 1;
    }

    // Последний элемент всей цепочки указывает на начало — цикл замкнут
    arr[size - 1 + (fragments - 1) * offset] = 0;
}


// Размер фрагмента = 1 МБ
const int FRAGMENT_SIZE = 1 * 1024 * 1024;

// Смещение между фрагментами = 1 МБ
const int OFFSET_SIZE = 1 * 1024 * 1024;


int main()
{
    // Выделяем огромный массив: 200 млн int → ~800 МБ
    int* arr = (int *)calloc(N, sizeof(int));

    if (arr == NULL) {
        fprintf(stderr, "Memory allocation failed for N: %d\n", N);
        exit(EXIT_FAILURE);
    }

    // Открываем CSV-файл для результатов
    FILE *out = fopen("result.csv", "w");

    // Заголовок CSV
    fprintf(out, "Fragments,Tacts\n");

    // Тестируем число фрагментов от 1 до 64
    for(int n = 1; n <= 64; n++) {

        // Создаём цепочку pointer chasing для n фрагментов
        fill_array(arr,
                   n,
                   OFFSET_SIZE / sizeof(int),   // смещение в элементах
                   FRAGMENT_SIZE / sizeof(int)); // размер фрагмента в элементах

        // Записываем: число фрагментов → средняя задержка (такты)
        fprintf(out, "%d,%lu\n", n, tacts(arr));
    }

    fclose(out); // закрываем файл

    free(arr);  // освобождаем память

    return 0;
}
