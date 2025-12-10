#include <stdio.h>
#include <stdlib.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <unistd.h>

#define MAX_N 100
#define SHM_MAX MAX_N + 4
int hash_table[1001];

// Global variables for cleanup
static int shmid = -1;
static int *M = NULL;

// Signal handler function
void cleanup(int signum) {
    if (M != NULL) {
        shmdt(M);
    }
    if (shmid != -1) {
        shmctl(shmid, IPC_RMID, NULL);
    }
    exit(signum);
}

int main(int argc, char *argv[]) {
    // Register signal handlers
    signal(SIGINT, cleanup);
    signal(SIGTERM, cleanup);

    int n;
    if (argc == 1) n = 10;
    else n = atoi(argv[1]);

    int key = ftok("/", 'A');
    if (key == -1) {
        perror("ftok");
        return 1;
    }

    // Create new shared memory segment
    shmid = shmget(key, SHM_MAX * sizeof(int), IPC_CREAT | IPC_EXCL | 0666);
    if (shmid == -1) {
        if (errno == EEXIST) {
            fprintf(stderr, "Error: Shared memory segment still exists. Please wait a moment and try again.\n");
        } else {
            perror("shmget error");
        }
        return 1;
    }

    M = (int *)shmat(shmid, NULL, 0);
    if (M == (int *)-1) {
        perror("shmat");
        cleanup(1);
        return 1;
    }

    M[0] = n;
    M[1] = 0;
    M[2] = 0;

    printf("Waiting for followers...\n");
    while (M[1] < n) {}

    for (int i = 0; i <= 1000; i++) {
        hash_table[i] = -1;
    }

    int rndm = 0;

    while (1) {
        srand(time(NULL) + rndm);
        int x = rand() % 99 + 1;

        M[3] = x;
        M[2] = 1;

        while (M[2] != 0) {}

        // Calculating Sum
        int sum = 0;
        for (int i = 3; i < 3 + n; i++) {
            printf("%d + ", M[i]);
            sum += M[i];
        }
        sum += M[3 + n];
        printf("%d = %d\n", M[3 + n], sum);

        if (hash_table[sum] != -1) {
            M[2] = -1;

            while (M[2] != 0) {}
            break;
        }

        hash_table[sum] = 1;
        rndm++;
    }

    cleanup(0);
    return 0;
}