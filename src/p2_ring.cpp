/*
Universidad del Valle de Guatemala
CC3086 Programación de Microprocesadores - Práctica 2
p2_ring.cpp: Búfer circular SPSC/SPMC con mutex+cond (sin busy-wait)
Autor: Luis Pedro Hernández, Fecha: 01/09/2025
*/
#include <pthread.h>
#include <cstdio>
#include <cstddef>
#include <atomic>
#include <chrono>
#include <vector>
#include <cstdlib>

constexpr std::size_t Q = 1024;

// Cola circular protegida con mutex y condvars.
struct Ring {
    int buf[Q];
    std::size_t head = 0, tail = 0, count = 0;

    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
    pthread_cond_t  not_full  = PTHREAD_COND_INITIALIZER;
    pthread_cond_t  not_empty = PTHREAD_COND_INITIALIZER;

    bool stop = false; // Señal para detener consumidores/productores.
};

void ring_push(Ring* r, int v){
    pthread_mutex_lock(&r->m);

    // Espera si está llena y no hay señal de stop.
    while(r->count == Q && !r->stop){
        pthread_cond_wait(&r->not_full, &r->m);
    }

    // Inserta solo si no se pidió detener.
    if(!r->stop){
        r->buf[r->head] = v;
        r->head = (r->head + 1) % Q;
        r->count++;
        pthread_cond_signal(&r->not_empty); // Despierta a consumidores.
    }

    pthread_mutex_unlock(&r->m);
}

bool ring_pop(Ring* r, int* out){
    pthread_mutex_lock(&r->m);

    // Espera si está vacía y no hay señal de stop.
    while(r->count == 0 && !r->stop){
        pthread_cond_wait(&r->not_empty, &r->m);
    }

    // Si está vacía y hay stop, termina.
    if(r->count == 0 && r->stop){
        pthread_mutex_unlock(&r->m);
        return false;
    }

    // Extrae un elemento.
    *out = r->buf[r->tail];
    r->tail = (r->tail + 1) % Q;
    r->count--;
    pthread_cond_signal(&r->not_full); // Despierta a productores.

    pthread_mutex_unlock(&r->m);
    return true;
}

static void ring_set_stop(Ring* r){
    // Marca stop y despierta a todos para que terminen.
    pthread_mutex_lock(&r->m);
    r->stop = true;
    pthread_cond_broadcast(&r->not_full);
    pthread_cond_broadcast(&r->not_empty);
    pthread_mutex_unlock(&r->m);
}

// Args para productor.
struct ArgsProducer {
    Ring* q;
    long items;
};

// Args para consumidor.
struct ArgsConsumer {
    Ring* q;
    std::atomic<long>* consumed;
};

void* producer(void* p) {
    // Produce 'items' y los pone en la cola.
    auto* a = static_cast<ArgsProducer*>(p);
    for(long i = 0; i < a->items; i++) {
        ring_push(a->q, (int)i);
    }
    return nullptr;
}

void* consumer(void* p) {
    // Consume hasta que ring_pop devuelve false.
    auto* a = static_cast<ArgsConsumer*>(p);
    int x;
    while(ring_pop(a->q, &x)) {
        a->consumed->fetch_add(1, std::memory_order_relaxed);
    }
    return nullptr;
}

static inline double now_s(){
    // Tiempo relativo en segundos.
    using clock = std::chrono::steady_clock;
    static auto t0 = clock::now();
    auto t = clock::now() - t0;
    return std::chrono::duration<double>(t).count();
}

// A) SPSC
int main(int argc, char* argv[]) { 
    long ITEMS = (argc > 1) ? std::atol(argv[1]) : 200000;    // Items a producir

    Ring q;
    std::atomic<long> consumed{0};
    ArgsProducer pa{&q, ITEMS};
    ArgsConsumer ca{&q, &consumed};

    pthread_t tp, tc;

    double t0 = now_s();

    // Inicia consumidor y productor (SPSC).
    pthread_create(&tc, nullptr, consumer, &ca);
    pthread_create(&tp, nullptr, producer, &pa);

    // Espera al productor y luego cierra la cola.
    pthread_join(tp, nullptr);
    ring_set_stop(&q);

    // Consumidor termina cuando ring_pop devuelve false.
    pthread_join(tc, nullptr);

    double t1 = now_s();

    long produced_total = ITEMS;
    long consumed_total = consumed.load();

    // Reporta métricas simples.
    std::printf("SPSC: produced = %ld  consumed = %ld  time = %.6fs  rate = %.2f items/s\n",
        produced_total, consumed_total, t1-t0,
        (t1>t0)? produced_total/(t1-t0) : 0.0);

    return 0;
}

// B) SPMC
// int main(int argc, char* argv[]){
//     int CONSUMERS = (argc > 1) ? std::atoi(argv[1]) : 4;    // Número de consumidores
//     long ITEMS = (argc > 2) ? std::atol(argv[2]) : 200000;  // Items a producir

//     Ring q;
//     std::atomic<long> consumed{0};

//     ArgsProducer ap{&q, ITEMS};
//     ArgsConsumer ac{&q, &consumed};

//     pthread_t tp;
//     std::vector<pthread_t> tc(CONSUMERS);

//     double t0 = now_s();
//     for(int i = 0; i < CONSUMERS; i++){
//         pthread_create(&tc[i], nullptr, consumer, &ac);
//     }
//     pthread_create(&tp, nullptr, producer, &ap);

//     // Esperar productor, luego cerrar la cola y esperar consumidores
//     pthread_join(tp, nullptr);
//     ring_set_stop(&q);

//     for(int i = 0; i < CONSUMERS; i++){
//         pthread_join(tc[i], nullptr);
//     }
//     double t1 = now_s();

//     long produced_total = ITEMS;
//     long consumed_total = consumed.load();

//     std::printf("SPMC: Consumers = %d  produced = %ld  consumed = %ld  time = %.6fs  rate = %.2f items/s\n",
//         CONSUMERS, produced_total, consumed_total, t1 - t0,
//         (t1 > t0)? produced_total / (t1 - t0) : 0.0);

//     return 0;
// }