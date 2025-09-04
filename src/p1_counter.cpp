/*
Universidad del Valle de Guatemala
CC3086 Programación de Microprocesadores - Práctica 2
p1_counter.cpp: Races en un contador global
Autor: Luis Pedro Hernández, Fecha: 01/09/2025
*/
#include <pthread.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <atomic>

// 1) Contador inseguro
struct Args {
    long iters;
    long* global;
    pthread_mutex_t* mtx;
};

void* worker_naive(void* p) {
    auto* a = static_cast<Args*>(p);
    for(long i = 0; i < a->iters; i++) {
        (*a->global)++;
    } // RACE intencionada
    return nullptr;
}

// 2A) Contador protegido con mutex
void* worker_mutex(void* p) {
    auto* a = static_cast<Args*>(p);
    for(long i = 0; i < a->iters; i++) {
        pthread_mutex_lock(a->mtx);
        (*a->global)++;
        pthread_mutex_unlock(a->mtx);
    }
    return nullptr;
}

// 2B) Contadores particionados por hilo
struct ArgsShard {
    long iters;
    long* mySlot;
};

void* worker_sharded(void* p) {
    auto* a = static_cast<ArgsShard*>(p);
    long local = 0;
    for(long i = 0; i < a->iters; i++) {
        local++;
    }
    *(a->mySlot) = local;
    return nullptr;
}

// 2C) Contador con atomic<long>
struct ArgsAtomic {
    long iters;
    std::atomic<long>* global;
};

void* worker_atomic(void* p){
    auto* a = static_cast<ArgsAtomic*>(p);
    for(long i = 0; i < a->iters; i++){
        (*a->global)++;
    }
    return nullptr;
}

// MAIN
int main(int argc, char** argv) {
    int T = (argc>1)? std::atoi(argv[1]) : 4;
    long it = (argc>2)? std::atol(argv[2]) : 1000000;
    long global = 0;

    pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
    std::vector<pthread_t> th(T);
    Args a{it, &global, &mtx};

    // Version insegura

    for(int i = 0; i < T; i++)
        pthread_create(&th[i], nullptr, worker_naive, &a);

    for(int i = 0; i < T; i++)
        pthread_join(th[i], nullptr);

    std::printf("NAIVE total = %ld (esperado = %ld)", global, (long)T*it);

    // Version con mutex

    global = 0;

    for(int i = 0; i < T; i++)
        pthread_create(&th[i], nullptr, worker_mutex, &a);

    for(int i = 0; i < T; i++)
        pthread_join(th[i], nullptr);

    std::printf("\nMUTEX total = %ld (esperado = %ld)\n", global, (long)T*it);

    // Version con contadores particionados

    std::vector<long> counters(T, 0);
    std::vector<ArgsShard> args(T);

    for(int i = 0; i < T; i++) {
        args[i] = ArgsShard{it, &counters[i]};
        pthread_create(&th[i], nullptr, worker_sharded, &args[i]);
    }

    for(int i = 0; i < T; i++)
        pthread_join(th[i], nullptr);

    global = 0;
    for (int i = 0; i < T; ++i) global += counters[i];
    
    std::printf("SHARDED total = %ld (esperado = %ld)\n", global, (long)T*it);

    // Version con atomic<long>

    std::atomic<long> global_atomic{0};
    ArgsAtomic aa{it, &global_atomic};

    for(int i=0; i<T; i++)
        pthread_create(&th[i], nullptr, worker_atomic, &aa);

    for(int i=0; i<T; i++)
        pthread_join(th[i], nullptr);

    std::printf("ATOMIC total = %ld (esperado = %ld)\n", global_atomic.load(), (long)T*it);
}

// TOMAR TIEMPOS
// #include <chrono>
// #include <cmath>

// // ---------- helpers de tiempo y estadística ----------
// static inline double now_s() {
//     using clock = std::chrono::steady_clock;
//     static auto t0 = clock::now();
//     auto t = clock::now() - t0;
//     return std::chrono::duration<double>(t).count();
// }

// static inline double mean(const std::vector<double>& v){
//     double s=0; for(double x: v) s+=x; return v.empty()?0:s/v.size();
// }
// static inline double stdev(const std::vector<double>& v){
//     if(v.size()<2) return 0.0;
//     double m=mean(v), s2=0;
//     for(double x: v){ double d=x-m; s2+=d*d; }
//     return std::sqrt(s2/(v.size()-1));
// }

// // ---------- enum de políticas y nombre legible ----------
// enum class Policy { NAIVE, MUTEX, SHARDED, ATOMIC };

// static const char* pname(Policy p){
//     switch(p){
//         case Policy::NAIVE:   return "NAIVE";
//         case Policy::MUTEX:   return "MUTEX";
//         case Policy::SHARDED: return "SHARDED";
//         case Policy::ATOMIC:  return "ATOMIC";
//     }
//     return "?";
// }

// // ---------- ejecuta UNA corrida de una política dada ----------
// struct BenchRes { long total; double secs; };

// static BenchRes run_once(Policy p, int T, long it){
//     std::vector<pthread_t> th(T);

//     if(p == Policy::NAIVE){
//         long global=0;
//         pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER; // no se usa, pero Args lo pide
//         Args a{it, &global, &mtx};

//         double t0 = now_s();
//         for(int i=0;i<T;i++) pthread_create(&th[i], nullptr, worker_naive, &a);
//         for(int i=0;i<T;i++) pthread_join(th[i], nullptr);
//         double t1 = now_s();

//         return {global, t1-t0};
//     }

//     if(p == Policy::MUTEX){
//         long global=0;
//         pthread_mutex_t mtx = PTHREAD_MUTEX_INITIALIZER;
//         Args a{it, &global, &mtx};

//         double t0 = now_s();
//         for(int i=0;i<T;i++) pthread_create(&th[i], nullptr, worker_mutex, &a);
//         for(int i=0;i<T;i++) pthread_join(th[i], nullptr);
//         double t1 = now_s();

//         pthread_mutex_destroy(&mtx);
//         return {global, t1-t0};
//     }

//     if(p == Policy::SHARDED){
//         std::vector<long> counters(T, 0);
//         std::vector<ArgsShard> args(T);
//         for(int i=0;i<T;i++) args[i] = ArgsShard{it, &counters[i]};

//         double t0 = now_s();
//         for(int i=0;i<T;i++) pthread_create(&th[i], nullptr, worker_sharded, &args[i]);
//         for(int i=0;i<T;i++) pthread_join(th[i], nullptr);
//         long global = 0; for(long v: counters) global += v;
//         double t1 = now_s();

//         return {global, t1-t0};
//     }

//     // ATOMIC
//     std::atomic<long> global_atomic{0};
//     ArgsAtomic aa{it, &global_atomic};

//     double t0 = now_s();
//     for(int i=0;i<T;i++) pthread_create(&th[i], nullptr, worker_atomic, &aa);
//     for(int i=0;i<T;i++) pthread_join(th[i], nullptr);
//     double t1 = now_s();

//     return {global_atomic.load(), t1-t0};
// }

// int main(int argc, char** argv) {
//     // Lista automática de hilos
//     std::vector<int> TS = {2, 4, 6, 8};

//     // (Opcional) si pasas un T por línea de comandos, corre solo ese T.
//     // Útil para pruebas rápidas: ./bin/programa 6
//     if (argc > 1) {
//         int t = std::atoi(argv[1]);
//         if (t > 0) TS = {t};
//     }

//     // Tamaños de trabajo (iters por hilo) y repeticiones
//     std::vector<long> ITERS = {100000, 1000000};  // ajusta si quieres
//     int REPS = 7;                                  // ≥5 como pide el enunciado

//     std::vector<Policy> policies = {
//         Policy::NAIVE, Policy::MUTEX, Policy::SHARDED, Policy::ATOMIC
//     };

//     // Cabecera CSV (una sola vez)
//     std::puts("policy,threads,iters,reps,mean_time_s,stdev_time_s,mean_ops_per_s,stdev_ops_per_s,last_total,last_expected");

//     for (int T : TS) {
//         for (auto p : policies) {
//             for (long it : ITERS) {
//                 long expected = (long)T * it;
//                 std::vector<double> times, opss;
//                 long last_total = -1;

//                 for (int r = 0; r < REPS; ++r) {
//                     auto r1 = run_once(p, T, it);
//                     last_total = r1.total;
//                     times.push_back(r1.secs);
//                     double ops = r1.secs > 0 ? (double)expected / r1.secs : 0.0;
//                     opss.push_back(ops);
//                 }

//                 double mt = mean(times), st = stdev(times);
//                 double mo = mean(opss),  so = stdev(opss);

//                 std::printf("%s,%d,%ld,%d,%.6f,%.6f,%.2f,%.2f,%ld,%ld\n",
//                     pname(p), T, it, REPS, mt, st, mo, so, last_total, expected);
//             }
//         }
//     }
//     return 0;
// }