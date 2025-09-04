/*
Universidad del Valle de Guatemala
CC3086 Programación de Microprocesadores - Práctica 4
p4_deadlock.cpp: Deadlock intencional, diagnóstico y corrección
Autor: Luis Pedro Hernández, Fecha: 02/09/2025
*/
#include <pthread.h>
#include <unistd.h>
#include <cstdio>

// Declara dos mutex globales A y B.
pthread_mutex_t A = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t B = PTHREAD_MUTEX_INITIALIZER;


// Versión con Deadlock
void* t1(void*) {
    // Bloquea primero el mutex A.
    pthread_mutex_lock(&A);
    // Duerme un poco para aumentar la probabilidad de interbloqueo.
    usleep(1000);
    // Intenta bloquear luego el mutex B (posible deadlock).
    pthread_mutex_lock(&B);
    // Imprime confirmación si logra llegar aquí.
    std::puts("t1 ok");
    return nullptr;
}

void* t2(void*) {
    // Bloquea primero el mutex B.
    pthread_mutex_lock(&B);
    // Duerme un poco para aumentar la probabilidad de interbloqueo.
    usleep(1000);
    // Intenta bloquear luego el mutex A (posible deadlock).
    pthread_mutex_lock(&A);
    // Imprime confirmación si logra llegar aquí.
    std::puts("t2 ok");
    return nullptr;
}

// Versión sin Deadlock
void lock_pair(pthread_mutex_t* m1, pthread_mutex_t* m2) {
    // Determina un orden total por dirección de memoria.
    pthread_mutex_t *first = m1 < m2 ? m1 : m2;
    pthread_mutex_t *second = m1 < m2 ? m2 : m1;
    // Bloquea siempre en el mismo orden para evitar ciclos.
    pthread_mutex_lock(first);
    pthread_mutex_lock(second);
}

void unlock_pair(pthread_mutex_t* m1, pthread_mutex_t* m2) {
    // Repite el mismo orden calculado.
    pthread_mutex_t *first = m1 < m2 ? m1 : m2;
    pthread_mutex_t *second = m1 < m2 ? m2 : m1;
    // Desbloquea en orden inverso al bloqueo.
    pthread_mutex_unlock(second);
    pthread_mutex_unlock(first);
}

// Hilos que usan el protocolo sin deadlock.
void* t1_no_deadlock(void*) { lock_pair(&A,&B); std::puts("t1 ok"); unlock_pair(&A,&B); return nullptr; }
void* t2_no_deadlock(void*) { lock_pair(&A,&B); std::puts("t2 ok"); unlock_pair(&A,&B); return nullptr; }

int main() {
    // Crea dos hilos.
    pthread_t x, y;
    pthread_create(&x, nullptr, t1_no_deadlock, nullptr);
    pthread_create(&y, nullptr, t2_no_deadlock, nullptr);
    // Espera a que ambos hilos terminen.
    pthread_join(x, nullptr);
    pthread_join(y, nullptr);
    return 0;
}