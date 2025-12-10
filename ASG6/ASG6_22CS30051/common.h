#ifndef COMMON_H
#define COMMON_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/sem.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>
#include <time.h>

/* Shared Memory Layout */
#define SHM_INTS 2001

/* Global variables in shared memory */
#define IDX_TIME         0    // simulated time in minutes (0 at 11:00am)
#define IDX_TABLES       1    // number of empty tables (initially 10)
#define IDX_NEXT_WAITER  2    // next waiter to serve a new customer (0–4)
#define IDX_COOKS        3    // number of cooks (initially 2)

/* Waiter areas (each of size 200 ints) */
#define WAITER_AREA_SIZE 200
#define WAITER_U_START   100
#define WAITER_V_START   300
#define WAITER_W_START   500
#define WAITER_X_START   700
#define WAITER_Y_START   900

/* Cooking queue area in shared memory */
#define COOK_QUEUE_START 1100
#define COOK_QUEUE_END   2000
/* Reserve two cells for indices: front (at 1100) and rear (at 1101).
   Orders (triplets) are stored starting at index 1102. */
#define CQ_FRONT         1100
#define CQ_REAR          1101
#define CQ_DATA_START    1102

/* Semaphore indices (in one semaphore set) */
#define SEM_MUTEX         0      // for shared memory (initial value = 1)
#define SEM_COOK          1      // to signal cooks (initial value = 0)
#define SEM_WAITER_BASE   2      // waiters U,V,W,X,Y at indices 2,3,4,5,6 (initially 0)
#define SEM_CUSTOMER_BASE 7      // customer semaphores for up to 200 customers (indices 7–206)

#define MAX_CUSTOMERS     200
#define NUM_WAITERS       5
#define MAX_SEMAPHORES    207

/* Time scaling (simulation): one minute = 100ms */
#define MINUTE_USEC 100000

/* Delays (in simulation minutes) */
#define ORDER_DELAY                1   // waiter takes 1 minute to take an order
#define COOKING_MINUTES_PER_PERSON 5   // 5 minutes per person for cooking
#define EATING_DELAY               30   // 30 minutes for eating

/* Operating hours: 11:00am to 3:00pm (0 to 240 minutes) */
#define CLOSE_TIME 240

/* Keys for IPC resources (using ftok) */
#define FTOK_PATH       "common.h"   // must exist in the same directory
#define FTOK_PROJ_SHM   'S'
#define FTOK_PROJ_SEM   'E'

/* Union for semctl */
union semun {
    int              val;
    struct semid_ds *buf;
    unsigned short  *array;
};

/* Simple semaphore wait/signal wrappers */
static void sem_op(int semid, int sem_num, int op) {
    struct sembuf sb;
    sb.sem_num = sem_num;
    sb.sem_op  = op;
    sb.sem_flg = 0;
    if (semop(semid, &sb, 1) == -1) {
        perror("semop error");
        exit(1);
    }
}

static void P(int semid, int sem_num) {
    sem_op(semid, sem_num, -1);
}

static void V(int semid, int sem_num) {
    sem_op(semid, sem_num, 1);
}

/* sim_delay simulates an operation delay.
   It locks the mutex, reads current time, adds the delay (if not going backwards),
   then sleeps for delay minutes (scaled to real time). */
static void sim_delay(int semid, int *shm, int delay) {
    int curr_time, new_time;
    P(semid, SEM_MUTEX);
    curr_time = shm[IDX_TIME];
    new_time = curr_time + delay;
    V(semid, SEM_MUTEX);

    usleep(delay * MINUTE_USEC);

    P(semid, SEM_MUTEX);
    if (new_time < shm[IDX_TIME]) {
        printf("Warning: time update failed (current: %d, attempted: %d)\n", shm[IDX_TIME], new_time);
    } else {
        shm[IDX_TIME] = new_time;
    }
    V(semid, SEM_MUTEX);
}

/* get_time reads the current simulated time from shared memory. */
static void get_time(int semid, int *shm, int *hour, int *min, char** s) {
    P(semid, SEM_MUTEX);
    int t = shm[IDX_TIME];
    V(semid, SEM_MUTEX);
    *hour = 11 + t / 60;
    *min = t % 60;
    if(*hour > 12) *hour -= 12;
    if (*hour >= 11 && *hour < 12) *s = "am";
    else *s = "pm";
}

#endif