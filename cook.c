#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>
#include <time.h>

#define SHM_SIZE 2000
#define MINUTE 100000 // 100 ms = 1 minute

int shmid, semid;
int *M;

struct sembuf wait_sem = {0, -1, 0};
struct sembuf signal_sem = {0, 1, 0};

void init_ipc() {
    key_t key = ftok(".", 'R');
    shmid = shmget(key, SHM_SIZE * sizeof(int), IPC_CREAT | 0666);
    M = (int *)shmat(shmid, NULL, 0);
    M[0] = 0; // time
    M[1] = 10; // empty tables
    M[2] = 0; // next waiter
    M[3] = 0; // cook orders
    semid = semget(key, 7, IPC_CREAT | 0666); // 1 mutex + 1 cook + 5 waiters
    semctl(semid, 0, SETVAL, 1); // mutex
    semctl(semid, 1, SETVAL, 0); // cook
    for (int i = 2; i < 7; i++) semctl(semid, i, SETVAL, 0); // waiters
}

void print_time(int t) {
    int hour = 11 + t / 60;
    int min = t % 60;
    printf("[%02d:%02d %s] ", hour % 24, min, (hour < 12 || hour == 24) ? "am" : "pm");
}

void cmain(int id) {
    char name = 'C' + (id - 1);
    semop(semid, &wait_sem, 1); // mutex
    print_time(M[0]);
    printf("%sCook %c is ready\n", id == 2 ? "\t" : "", name);
    fflush(stdout);
    semop(semid, &signal_sem, 1);

    while (1) {
        wait_sem.sem_num = 1;
        semop(semid, &wait_sem, 1); // wait on cook semaphore
        semop(semid, &wait_sem, 1); // mutex
        if (M[0] >= 240 && M[3] == 0) {
            for (int i = 2; i < 7; i++) {
                signal_sem.sem_num = i;
                semop(semid, &signal_sem, 1); // wake waiters
            }
            print_time(M[0]);
            printf("Cook %c: Leaving\n", name);
            fflush(stdout);
            semop(semid, &signal_sem, 1);
            exit(0);
        }
        if (M[3] == 0) {
            semop(semid, &signal_sem, 1);
            continue;
        }
        int front = 1100;
        int waiter = M[front], cust = M[front + 1], count = M[front + 2];
        M[3]--;
        for (int i = 0; i < 597; i++) M[front + i] = M[front + i + 3];
        print_time(M[0]);
        printf("%sCook %c: Preparing order (Waiter %c, Customer %d, Count %d)\n", 
               (waiter == 0 || waiter == 4) ? "\t" : "", name, 'U' + waiter, cust, count);
        fflush(stdout);
        semop(semid, &signal_sem, 1);

        int curr_time = M[0];
        usleep(count * 5 * MINUTE);
        semop(semid, &wait_sem, 1);
        M[0] = curr_time + count * 5;
        print_time(M[0]);
        printf("%sCook %c: Prepared order (Waiter %c, Customer %d, Count %d)\n", 
               (waiter == 0 || waiter == 4) ? "\t" : "", name, 'U' + waiter, cust, count);
        fflush(stdout);
        signal_sem.sem_num = 2 + waiter;
        semop(semid, &signal_sem, 1);
        semop(semid, &signal_sem, 1);
    }
}

int main() {
    init_ipc();
    pid_t pid1 = fork();
    if (pid1 == 0) cmain(1); // Cook C
    pid_t pid2 = fork();
    if (pid2 == 0) cmain(2); // Cook D
    wait(NULL);
    wait(NULL);
    return 0;
}