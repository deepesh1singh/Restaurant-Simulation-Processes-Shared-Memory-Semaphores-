#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>

#define SHM_SIZE 2000
#define MINUTE 100000

int shmid, semid;
int *M;

struct sembuf wait_sem = {0, -1, 0};
struct sembuf signal_sem = {0, 1, 0};

void print_time(int t) {
    int hour = 11 + t / 60;
    int min = t % 60;
    printf("[%02d:%02d %s] ", hour % 24, min, (hour < 12 || hour == 24) ? "am" : "pm");
}

void wmain(int id) {
    char name = 'U' + id;
    semop(semid, &wait_sem, 1);
    print_time(M[0]);
    printf("%sWaiter %c is ready\n", id == 0 ? "" : "\t", name);
    fflush(stdout);
    semop(semid, &signal_sem, 1);

    int base = 100 + id * 200;
    M[base] = 0; // PO
    M[base + 1] = 0; // FR

    while (1) {
        wait_sem.sem_num = 2 + id;
        semop(semid, &wait_sem, 1); // wait on waiter semaphore
        semop(semid, &wait_sem, 1); // mutex
        if (M[0] >= 240 && M[base] == 0 && M[base + 1] == 0) {
            print_time(M[0]);
            printf("\t%sWaiter %c leaving (no more customer to serve)\n", id == 2 ? "\t" : "", name);
            fflush(stdout);
            semop(semid, &signal_sem, 1);
            exit(0);
        }
        if (M[base + 1] != 0) { // Food ready
            int cust = M[base + 1];
            M[base + 1] = 0;
            print_time(M[0]);
            printf("\t%sWaiter %c: Serving food to Customer %d\n", id == 0 ? "" : "\t", name, cust);
            fflush(stdout);
            signal_sem.sem_num = 7 + cust - 1;
            semop(semid, &signal_sem, 1);
        } else if (M[base] > 0) { // New customer
            int cust = M[base + 2], count = M[base + 3];
            M[base]--;
            for (int i = 0; i < 196; i++) M[base + 2 + i] = M[base + 4 + i];
            print_time(M[0]);
            printf("\t%sWaiter %c: Placing order for Customer %d (count = %d)\n", 
                   id == 0 ? "" : "\t", name, cust, count);
            fflush(stdout);
            int curr_time = M[0];
            semop(semid, &signal_sem, 1);
            usleep(MINUTE);
            semop(semid, &wait_sem, 1);
            M[0] = curr_time + 1;
            int back = 1100 + M[3] * 3;
            M[back] = id; M[back + 1] = cust; M[back + 2] = count;
            M[3]++;
            signal_sem.sem_num = 1;
            semop(semid, &signal_sem, 1);
        }
        semop(semid, &signal_sem, 1);
    }
}

int main() {
    key_t key = ftok(".", 'R');
    shmid = shmget(key, SHM_SIZE * sizeof(int), 0666);
    M = (int *)shmat(shmid, NULL, 0);
    semid = semget(key, 7, 0666);

    for (int i = 0; i < 5; i++) {
        pid_t pid = fork();
        if (pid == 0) wmain(i);
    }
    for (int i = 0; i < 5; i++) wait(NULL);
    return 0;
}