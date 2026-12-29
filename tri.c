#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include "structures.h"
#include <pthread.h>

typedef struct pipes {
    int routage[2];
    int A[2];
    int B[2];
    int C[2];
}pipes;

typedef struct arg_zone {
    zone *z;
    int fd_lecture;
}arg_zone;

pid_t pid_affichage;
pthread_t tid_tri;

volatile sig_atomic_t arret = 0;

void handler(int sig) {
    arret = 1;
}
void* supervision(void *arg) {  
    return NULL;

}

void* tri(void* arg) {
    return NULL;
}

void* thread_zone(void* arg) {
    arg_zone *az = (arg_zone *)arg;
    (void)az;
    return NULL;
}

int main( int argc , char * argv []) {
    int ret;
    pid_affichage = atoi(argv[1]);
    pid_t pid_main = getppid();

    tid_tri = pthread_self();

    struct sigaction sa;
    sa.sa_flags = 0;
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = handler;

    sigaction(SIGUSR1, &sa, NULL);

    pipes context;
    pipe(context.routage);
    pipe(context.A);
    pipe(context.B);
    pipe(context.C);
    
    pthread_t t_tri, t_a, t_b, t_c, t_supervision;

    ret = pthread_create(&t_tri, NULL, tri, &context);
    if (ret != 0) { // pthread_create renvoie un code > 0 en cas d'erreur
        fprintf(stderr, "Erreur pthread_create t_tri: %d\n", ret);
        return EXIT_FAILURE;
    }

    zone zA = { .lettre = 'A', .total_colis = 0, .total_poids = 0.0 };
    zone zB = { .lettre = 'B', .total_colis = 0, .total_poids = 0.0 };
    zone zC = { .lettre = 'C', .total_colis = 0, .total_poids = 0.0 };

    arg_zone argA = { .z = &zA, .fd_lecture = context.A[0] };
    arg_zone argB = { .z = &zB, .fd_lecture = context.B[0] };
    arg_zone argC = { .z = &zC, .fd_lecture = context.C[0] };

    ret = pthread_create(&t_a, NULL, thread_zone, &argA);
    if (ret != 0) {
        fprintf(stderr, "Erreur pthread_create t_a: %d\n", ret);
        return EXIT_FAILURE;
    }

    ret = pthread_create(&t_b, NULL, thread_zone, &argB);
    if (ret != 0) {
        fprintf(stderr, "Erreur pthread_create t_b: %d\n", ret);
        return EXIT_FAILURE;
    }

    ret = pthread_create(&t_c, NULL, thread_zone, &argC);
    if (ret != 0) {
        fprintf(stderr, "Erreur pthread_create t_c: %d\n", ret);
        return EXIT_FAILURE;
    }

    ret = pthread_create(&t_supervision, NULL, supervision, NULL);
    if (ret != 0) { // pthread_create renvoie un code > 0 en cas d'erreur
        fprintf(stderr, "Erreur pthread_create t_supervision: %d\n", ret);
        return EXIT_FAILURE;
    }
}