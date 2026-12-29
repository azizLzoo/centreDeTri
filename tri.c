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
    int fd_ecriture;
}arg_zone;

pid_t pid_affichage;
pthread_t tid_tri;

volatile sig_atomic_t arret = 0;
pthread_mutex_t mutex_sup = PTHREAD_MUTEX_INITIALIZER;

void handler(int sig) {
    arret = 1;
}
void* supervision(void *arg) {
    int fd_lecture = *(int *)arg;
    colis c;
    etat_centre etat = {0};
    etat.zA.lettre = 'A';
    etat.zB.lettre = 'B';
    etat.zC.lettre = 'C';

    int fd_ecriture = open("fifo_affichage", O_WRONLY);
    if (fd_ecriture == -1) {
        perror("open fifo_affichage");
        close(fd_lecture);
        return NULL;
    }

    while (read(fd_lecture, &c, sizeof(colis)) > 0) {
        etat.total_colis += 1;
        etat.poids_total += c.poids;
        etat.dernier_colis = c;

        switch (c.dest) {
            case 'A':
                etat.zA.total_colis += 1;
                etat.zA.total_poids += c.poids;
                break;
            case 'B':
                etat.zB.total_colis += 1;
                etat.zB.total_poids += c.poids;
                break;
            case 'C':
                etat.zC.total_colis += 1;
                etat.zC.total_poids += c.poids;
                break;
            default:
                break;
        }

        write(fd_ecriture, &etat, sizeof(etat_centre));

        if (etat.total_colis == 20) {
            pthread_kill(tid_tri, SIGUSR1);
            break;
        }
    }

    close(fd_ecriture);
    close(fd_lecture);
    return NULL;
}

void* tri(void* arg) {
    pipes *context = (pipes*) arg;
    colis c;
    while(read(context->routage[0], &c, sizeof(colis)) > 0) {
        if(c.id > 0 && c.poids >0) {
            if(c.dest == 'A') {
                write(context->A[1], &c, sizeof(colis));
            }
            else if(c.dest == 'C') {
                write(context->C[1], &c, sizeof(colis));
            }
            else if (c.dest == 'B') {
                write(context->B[1], &c, sizeof(colis));
            }
        }
    }
    close(context->A[1]);
    close(context->B[1]);
    close(context->C[1]);


    return NULL;
}

void* thread_zone(void* arg) {
    arg_zone *az = (arg_zone *)arg;
    colis c;
    while(read(az->fd_lecture,&c, sizeof(colis) ) > 0) {
        az->z->total_colis +=1;
        az->z->total_poids += c.poids;
        pthread_mutex_lock(&mutex_sup);
        write(az->fd_ecriture, &c, sizeof(colis));
        pthread_mutex_unlock(&mutex_sup);
    }

    close(az->fd_lecture);
    return NULL;
}

int main( int argc , char * argv []) {
    if(argc != 2) {
        printf("erreur d'utilisation");
        return EXIT_FAILURE;
    }

    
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
    int pipe_zone_supervision[2];
    pipe(pipe_zone_supervision);

    ret = pthread_create(&t_tri, NULL, tri, &context);
    if (ret != 0) { // pthread_create renvoie un code > 0 en cas d'erreur
        fprintf(stderr, "Erreur pthread_create t_tri: %d\n", ret);
        return EXIT_FAILURE;
    }

    zone zA = { .lettre = 'A', .total_colis = 0, .total_poids = 0.0 };
    zone zB = { .lettre = 'B', .total_colis = 0, .total_poids = 0.0 };
    zone zC = { .lettre = 'C', .total_colis = 0, .total_poids = 0.0 };

    arg_zone argA = { .z = &zA, .fd_lecture = context.A[0], .fd_ecriture = pipe_zone_supervision[1] };
    arg_zone argB = { .z = &zB, .fd_lecture = context.B[0], .fd_ecriture = pipe_zone_supervision[1] };
    arg_zone argC = { .z = &zC, .fd_lecture = context.C[0], .fd_ecriture = pipe_zone_supervision[1] };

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

    ret = pthread_create(&t_supervision, NULL, supervision, &pipe_zone_supervision[0]);
    if (ret != 0) { // pthread_create renvoie un code > 0 en cas d'erreur
        fprintf(stderr, "Erreur pthread_create t_supervision: %d\n", ret);
        return EXIT_FAILURE;
    }

    // --- fin de la mise en place des threads et des pipes ( communication inter-threads) ---

    int fd_transfert;

    fd_transfert = open("transfert_commande",O_RDONLY);
    if(fd_transfert == -1){
        perror("open transfert commande");
        return EXIT_FAILURE;
    }
    commande cmd;
    while (!arret) {
        ssize_t n = read(fd_transfert, &cmd, sizeof(commande));

        if (n == sizeof(commande)) {
            if (cmd.type == CMD_COLIS) {
                write(context.routage[1], &cmd.c, sizeof(colis));
            } else if (cmd.type == CMD_QUIT) {
                arret = 1;
                break;
            }
            else if(cmd.type == CMD_ETAT) {
                kill(pid_affichage, SIGUSR1);
            } 
        } else if (n == 0) {
            break; //le pipe a été fermé par main.c
        } 
    }

    // --- arrêt des threads  ---
    close(context.routage[1]);
    pthread_join(t_tri, NULL);
    pthread_join(t_a, NULL);
    pthread_join(t_b, NULL);
    pthread_join(t_c, NULL);

    close(pipe_zone_supervision[1]);
    pthread_join(t_supervision, NULL);

    // --- nettoyage des descripteurs restants et du mutex ---
    close(context.routage[0]);
    close(fd_transfert);
    pthread_mutex_destroy(&mutex_sup);

    // --- envoi du signal d'arrêt aux autres processus ---
    kill(pid_affichage, SIGTERM);
    kill(pid_main, SIGTERM);

    return EXIT_SUCCESS;
}