/*
Universidad del Valle de Guatemala
CC3086 Programación de Microprocesadores - Práctica 3
p3_rw.cpp: Lectores/Escritores y equidad
Autor: Luis Pedro Hernández, Fecha: 02/09/2025
*/
#include <pthread.h>
#include <vector>
#include <cstdint>
#include <cstdio>

constexpr int NBUCKET = 1024;

// Nodo de la lista enlazada para colisiones.
struct Node {
    int k, v;
    Node* next;
};

// Función hash que mapea la clave a un bucket.
static inline int h(int k){ return k % (NBUCKET - 1); }

// Mapa con bloqueo de lectura/escritura.
struct Map {
    Node* b[NBUCKET]{};                  // Arreglo de buckets (listas).
    pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER; // RWLock para concurrencia.
};

// Mapa con mutex.
struct MapMtx {
    Node* b[NBUCKET]{};                  // Arreglo de buckets (listas).
    pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;    // Mutex para exclusión mutua.
};

// Lectura con rwlock (múltiples lectores pueden entrar).
int map_get(Map* m, int k){
    pthread_rwlock_rdlock(&m->rw);       // Toma el lock de solo lectura.
    Node* current = m->b[h(k)];          // Selecciona la lista del bucket.
    while(current){
        if(current->k == k){
            int val = current->v;        // Guarda el valor encontrado.
            pthread_rwlock_unlock(&m->rw); // Libera el lock antes de retornar.
            return val;
        }
        current = current->next;         // Avanza al siguiente nodo.
    }
    pthread_rwlock_unlock(&m->rw);       // Libera si no se encontró.
    return 0;                            // Retorna 0 si no existe la clave.
}

// Lectura con mutex (exclusión total durante la operación).
int map_get_mtx(MapMtx* m, int k){
    pthread_mutex_lock(&m->m);           // Toma el mutex.
    Node* current = m->b[h(k)];          // Selecciona la lista del bucket.
    while(current){
        if(current->k == k){
            int val = current->v;        // Guarda el valor encontrado.
            pthread_mutex_unlock(&m->m); // Libera el mutex antes de retornar.
            return val;
        }
        current = current->next;         // Avanza al siguiente nodo.
    }
    pthread_mutex_unlock(&m->m);         // Libera si no se encontró.
    return 0;                            // Retorna 0 si no existe la clave.
}

// Escritura con rwlock (requiere lock de escritura).
void map_put(Map* m, int k, int v){
    pthread_rwlock_wrlock(&m->rw);       // Toma el lock de escritura.
    Node*& head = m->b[h(k)];            // Referencia a la cabeza del bucket.

    // Busca si la clave ya existe para actualizar.
    for(Node* current = head; current; current = current->next){
        if(current->k == k){
            current->v = v;              // Actualiza el valor si existe.
            pthread_rwlock_unlock(&m->rw); // Libera y retorna.
            return;
        }
    }

    // Inserta al frente si no existe.
    Node* n = new Node{ k, v, head };    // Crea un nuevo nodo.
    head = n;                            // Lo inserta al inicio.
    pthread_rwlock_unlock(&m->rw);       // Libera el lock.
}

// Escritura con mutex.
void map_put_mtx(MapMtx* m, int k, int v){
    pthread_mutex_lock(&m->m);           // Toma el mutex.
    Node*& head = m->b[h(k)];            // Referencia a la cabeza del bucket.

    // Busca si la clave ya existe para actualizar.
    for(Node* current = head; current; current = current->next){
        if(current->k == k){
            current->v = v;              // Actualiza el valor si existe.
            pthread_mutex_unlock(&m->m); // Libera y retorna.
            return;
        }
    }

    // Inserta al frente si no existe.
    Node* n = new Node{ k, v, head };    // Crea un nuevo nodo.
    head = n;                            // Lo inserta al inicio.
    pthread_mutex_unlock(&m->m);         // Libera el mutex.
}

// Main de prueba para rwlock
// int main(){
//     Map M{};
//     map_put(&M, 42, 99);
//     map_put(&M, 13, 7);
//     map_put(&M, 42, 100);

//     std::printf("get(42) = %d\n", map_get(&M, 42));
//     std::printf("get(13) = %d\n", map_get(&M, 13));
//     std::printf("get(7) = %d\n",  map_get(&M, 7));
//     return 0;
// }

// Main de prueba para mutex
int main(){
    MapMtx M{};
    map_put_mtx(&M, 42, 99);
    map_put_mtx(&M, 13, 7);
    map_put_mtx(&M, 42, 100);

    std::printf("get(42) = %d\n", map_get_mtx(&M, 42));
    std::printf("get(13) = %d\n", map_get_mtx(&M, 13));
    std::printf("get(7) = %d\n",  map_get_mtx(&M, 7));
    return 0;
}

// TOMAR TIEMPOS
// #include <vector>
// #include <random>
// #include <chrono>
// #include <cmath>
// #include <cstdlib>
// #include <pthread.h>

// // --- Parámetros controlados (evitan crecimiento descontrolado de la tabla) ---
// constexpr int PRELOAD_KEYS = NBUCKET * 8;   // universo de claves activas (pequeño y estable)

// // --- Timer ---
// static inline double now_s(){
//     using clock = std::chrono::steady_clock;
//     static auto t0 = clock::now();
//     auto t = clock::now() - t0;
//     return std::chrono::duration<double>(t).count();
// }

// // --- Estadística ---
// static inline double mean(const std::vector<double>& v){
//     double s=0; for(double x:v) s+=x; return v.empty()?0:s/v.size();
// }
// static inline double stdev(const std::vector<double>& v){
//     if(v.size()<2) return 0.0;
//     double m=mean(v), s2=0;
//     for(double x:v){ double d=x-m; s2+=d*d; }
//     return std::sqrt(s2/(v.size()-1));
// }

// // --- Políticas a comparar ---
// enum class Policy { RWLOCK, MUTEX };
// static const char* pname(Policy p){
//     return (p==Policy::RWLOCK) ? "RWLOCK" : "MUTEX";
// }

// // --- Preload: llenamos un rango fijo de claves para garantizar hits en lecturas ---
// static void preload_rw(Map* M, int nkeys){
//     for(int i=0;i<nkeys;i++) map_put(M, i, i+1);
// }
// static void preload_mtx(MapMtx* M, int nkeys){
//     for(int i=0;i<nkeys;i++) map_put_mtx(M, i, i+1);
// }

// // --- Args del worker (incluye barrera para arranque alineado) ---
// struct Args {
//     Policy pol;
//     void*  map;
//     int    read_pct;      // 90, 70, 50
//     long   ops;           // operaciones por hilo
//     uint32_t seed;        // semilla por hilo
//     pthread_barrier_t* bar;
// };

// // --- Worker: mismo código para ambas políticas; cambia la API que invoca ---
// static void* worker(void* p){
//     auto* a = static_cast<Args*>(p);
//     std::mt19937 rng(a->seed);
//     std::uniform_int_distribution<int> keydist(0, PRELOAD_KEYS - 1);
//     std::uniform_int_distribution<int> pick(0, 99);

//     // Arranque sincronizado (todos los hilos + el main)
//     pthread_barrier_wait(a->bar);

//     if(a->pol == Policy::RWLOCK){
//         auto* M = static_cast<Map*>(a->map);
//         for(long i=0;i<a->ops;i++){
//             int k = keydist(rng);
//             if(pick(rng) < a->read_pct) {
//                 (void) map_get(M, k);
//             } else {
//                 map_put(M, k, k+1);
//             }
//         }
//     } else { // MUTEX
//         auto* M = static_cast<MapMtx*>(a->map);
//         for(long i=0;i<a->ops;i++){
//             int k = keydist(rng);
//             if(pick(rng) < a->read_pct) {
//                 (void) map_get_mtx(M, k);
//             } else {
//                 map_put_mtx(M, k, k+1);
//             }
//         }
//     }
//     return nullptr;
// }

// // --- Ejecuta UNA configuración y devuelve segundos transcurridos ---
// static double run_once(Policy pol, int T, long OPS, int read_pct){
//     // 1) Construir y pre-cargar FUERA de la medición
//     Map MRW; MapMtx MMTX;
//     void* M = nullptr;

//     if(pol == Policy::RWLOCK){
//         Map fresh{}; MRW = fresh;
//         preload_rw(&MRW, PRELOAD_KEYS);
//         M = &MRW;
//     } else {
//         MapMtx fresh{}; MMTX = fresh;
//         preload_mtx(&MMTX, PRELOAD_KEYS);
//         M = &MMTX;
//     }

//     // 2) Preparar hilos + barrera local
//     pthread_barrier_t bar;
//     pthread_barrier_init(&bar, nullptr, T + 1); // +1 por el hilo principal

//     std::vector<pthread_t> th(T);
//     std::vector<Args> args(T);
//     for(int i=0;i<T;i++){
//         args[i] = Args{ pol, M, read_pct, OPS,
//                         (uint32_t)(0xA11Cu + 997u*i + 131u*read_pct),
//                         &bar };
//         pthread_create(&th[i], nullptr, worker, &args[i]);
//     }

//     // 3) Medir SOLO el tramo de trabajo
//     double t0 = now_s();
//     pthread_barrier_wait(&bar);             // liberar inicio simultáneo
//     for(int i=0;i<T;i++) pthread_join(th[i], nullptr);
//     double t1 = now_s();

//     pthread_barrier_destroy(&bar);
//     return t1 - t0;
// }

// // --- MAIN: barre mixes → políticas → hilos → tamaño; repite y emite CSV ordenado ---
// int main(int argc, char** argv){
//     // ./p3_rw [reps]
//     int REPS = (argc > 1) ? std::atoi(argv[1]) : 7;  // ≥5

//     // Orden lógico para análisis:
//     //   read_pct (90,70,50) → policy (RWLOCK, MUTEX) → threads → ops
//     const std::vector<int>    READS   = {90, 70, 50};
//     const std::vector<Policy> POLICIES= {Policy::RWLOCK, Policy::MUTEX};
//     const std::vector<int>    THREADS = {2, 4, 6, 8};
//     const std::vector<long>   OPS_SET = {100000, 1000000};

//     // Cabecera CSV
//     std::puts("read_pct,policy,threads,ops_per_thread,reps,mean_time_s,stdev_time_s,mean_ops_per_s,stdev_ops_per_s");

//     for(int r : READS){
//         for(auto p : POLICIES){
//             for(int T : THREADS){
//                 for(long per_thread : OPS_SET){
//                     std::vector<double> times, rates;
//                     times.reserve(REPS); rates.reserve(REPS);

//                     for(int rep=0; rep<REPS; ++rep){
//                         double sec = run_once(p, T, per_thread, r);
//                         times.push_back(sec);
//                         double total_ops = (double)T * per_thread;
//                         rates.push_back(sec>0 ? total_ops/sec : 0.0);
//                     }

//                     std::printf("%d,%s,%d,%ld,%d,%.6f,%.6f,%.2f,%.2f\n",
//                         r, pname(p), T, per_thread, REPS,
//                         mean(times), stdev(times), mean(rates), stdev(rates));
//                 }
//             }
//         }
//     }

//     return 0;
// }