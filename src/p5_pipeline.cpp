/*
Universidad del Valle de Guatemala
CC3086 Programación de Microprocesadores - Práctica 5
p4_deadlock.cpp: Pipeline por etapas con pthread_barrier_t y pthread_once
Autor: Luis Pedro Hernández, Fecha: 03/09/2025
*/
#include <pthread.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

constexpr int TICKS = 1000;

static pthread_barrier_t barrier;
static pthread_once_t once_flag = PTHREAD_ONCE_INIT;

static int gen_buf[TICKS];
static int filt_buf[TICKS];
static long long acc_result = 0;

static inline int producir(int t) { return t * 2 + 1; }
static inline int filtrar(int x) { return (x % 3 == 0) ? 0 : x; }
static inline int reducir(int y) { return y; }

static void init_shared() {
    std::memset(gen_buf, 0, sizeof(gen_buf));
    std::memset(filt_buf, 0, sizeof(filt_buf));
    acc_result = 0;
}

void* stage(void* p) {
    long id = (long)p;

    // Asegura que init_shared se ejecute solo una vez
    pthread_once(&once_flag, init_shared);

    for (int t = 0; t < TICKS; t++) {
        // Etapa 1: Generar
        if (id == 1) {
            gen_buf[t] = producir(t);
        }

        // Esperar a que la etapa 1 termine antes de pasar a la etapa 2
        pthread_barrier_wait(&barrier);

        // Etapa 2: Filtrar
        if (id == 2) {
            filt_buf[t] = filtrar(gen_buf[t]);
        }

        // Esperar a que la etapa 2 termine antes de pasar a la etapa 3
        pthread_barrier_wait(&barrier);

        // Etapa 3: Reducir
        if (id == 3) {
            acc_result += reducir(filt_buf[t]);
            if ((t + 1) % 250 == 0) {
                std::printf("Tick %d, acumulado = %lld\n", t + 1, acc_result);
            }
        }
    }

    return nullptr;
}

int main() {
    pthread_t h1, h2, h3;

    // Inicializa la barrera para 3 hilos
    pthread_barrier_init(&barrier, NULL, 3);

    // Crear 3 hilos para cada etapa
    pthread_create(&h1, 0, stage, (void*)1);
    pthread_create(&h2, 0, stage, (void*)2);
    pthread_create(&h3, 0, stage, (void*)3);

    // Esperar a que los hilos terminen
    pthread_join(h1, 0);
    pthread_join(h2, 0);
    pthread_join(h3, 0);

    // Destruye la barrera
    pthread_barrier_destroy(&barrier);

    // Imprime el resultado final
    std::printf("Resultado final = %lld\n", acc_result);
    return 0;
}

