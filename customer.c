#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/wait.h>

#define SHM_SIZE 2000
#define MINUTE 100000 // 100 ms = 1 minute

int shmid, semid;
int *M;

struct sembuf wait_sem = {0, -1, 0};
struct sembuf signal_sem = {0, 1, 0};

void print_time(int t) {
    int hour = 11 + t / 60;
    int min = t % 60;
    printf("[%02d:%02d %s] ", hour % 24, min, (hour < 12 || hour == 24) ? "am" : "pm");
}

void cmain(int id, int arrival, int count) {
    semop(semid, &wait_sem, 1); // Lock mutex
    if (arrival >= 240 || M[1] == 0) {
        print_time(arrival >= 240 ? 240 : M[0]);
        printf("\t\t\t\t\tCustomer %d leaves (%s)\n", id, arrival >= 240 ? "late arrival" : "no empty table");
        fflush(stdout);
        semop(semid, &signal_sem, 1);
        exit(0);
    }
    if (arrival > M[0]) M[0] = arrival; // Update time if arrival is later
    M[1]--; // Take a table
    int waiter = M[2];
    M[2] = (M[2] + 1) % 5;
    print_time(M[0]);
    printf("Customer %d arrives (count = %d)\n", id, count);
    fflush(stdout);

    // Place order in waiter's queue
    int base = 100 + waiter * 200;
    int back = base + 2 + M[base] * 2;
    M[back] = id; M[back + 1] = count;
    M[base]++;
    signal_sem.sem_num = 2 + waiter; // Signal waiter
    semop(semid, &signal_sem, 1);
    semop(semid, &signal_sem, 1); // Release mutex

    // Wait for waiter to take order
    wait_sem.sem_num = 7 + id - 1;
    semop(semid, &wait_sem, 1);
    semop(semid, &wait_sem, 1); // Lock mutex
    print_time(M[0]);
    printf("\tCustomer %d: Order placed to Waiter %c\n", id, 'U' + waiter);
    fflush(stdout);
    semop(semid, &signal_sem, 1); // Release mutex

    // Wait for food to be served
    semop(semid, &wait_sem, 1);
    semop(semid, &wait_sem, 1); // Lock mutex
    print_time(M[0]);
    printf("\t\tCustomer %d gets food [Waiting time = %d]\n", id, M[0] - arrival);
    fflush(stdout);
    int curr_time = M[0];
    semop(semid, &signal_sem, 1); // Release mutex

    // Eat for 30 minutes
    usleep(30 * MINUTE);
    semop(semid, &wait_sem, 1); // Lock mutex
    M[0] = curr_time + 30;
    M[1]++; // Free the table
    print_time(M[0]);
    printf("\t\t\tCustomer %d finishes eating and leaves\n", id);
    fflush(stdout);
    semop(semid, &signal_sem, 1); // Release mutex
    exit(0);
}

int main() {
    key_t key = ftok(".", 'R');
    shmid = shmget(key, SHM_SIZE * sizeof(int), 0666);
    if (shmid == -1) { perror("shmget failed"); exit(1); }
    M = (int *)shmat(shmid, NULL, 0);
    semid = semget(key, 7, 0666);
    if (semid == -1) { perror("semget failed"); exit(1); }
    int sem_customer = semget(key + 1, 64, IPC_CREAT | 0666);
    for (int i = 0; i < 64; i++) semctl(sem_customer, i, SETVAL, 0);

    FILE *fp = fopen("customers.txt", "r");
    if (!fp) { perror("fopen failed"); exit(1); }
    int id, arrival, count, prev_arrival = 0;
    while (fscanf(fp, "%d", &id) == 1 && id != -1) {
        fscanf(fp, "%d %d", &arrival, &count);
        usleep((arrival - prev_arrival) * MINUTE);
        pid_t pid = fork();
        if (pid == 0) cmain(id, arrival, count);
        prev_arrival = arrival;
    }
    fclose(fp);

    for (int i = 0; i < 64; i++) wait(NULL);
    shmctl(shmid, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
    semctl(sem_customer, 0, IPC_RMID);
    return 0;
}