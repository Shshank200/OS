#include "common.h"

int semid, shm_id;
int *shm;
/* cmain: behavior of a customer.
   The customer first updates the simulation time to its arrival time.
   If the arrival time is past closing or if no table is available, the customer leaves.
   Otherwise, it occupies a table, selects a waiter (round‑robin using M[2]), writes its order
   (its id and party size) into that waiter’s area and signals the waiter.
   It then waits on its dedicated semaphore twice – once for the order-taking and once for food served.
   Finally, it simulates eating for 30 minutes and frees the table. */
   void cmain(int cust_id, int arrival_time, int party_size, int semid, int *shm) {
    int min, hour;
    char* s = "am";
    get_time(semid, shm, &hour, &min, &s);

    P(semid, SEM_MUTEX);
    if(arrival_time > shm[IDX_TIME]) {
        shm[IDX_TIME] = arrival_time;
    }
    V(semid, SEM_MUTEX);

    if(arrival_time > CLOSE_TIME) {
        get_time(semid, shm, &hour, &min, &s);
        P(semid, SEM_MUTEX);
        printf("[%02d:%02d %s]                    Customer %d leaves (late arrival)\n", hour, min, s, cust_id);
        fflush(stdout);
        V(semid, SEM_MUTEX);
        exit(0);
    }

    P(semid, SEM_MUTEX);
    if(shm[IDX_TABLES] > 0) {
        shm[IDX_TABLES]--;  // occupy a table
        V(semid, SEM_MUTEX);
    } else {
        V(semid, SEM_MUTEX);
        get_time(semid, shm, &hour, &min, &s);
        P(semid, SEM_MUTEX);
        printf("[%02d:%02d %s]                    Customer %d leaves (no empty table)\n", hour, min, s, cust_id);
        fflush(stdout);
        V(semid, SEM_MUTEX);
        exit(0);
    }

    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s] Customer %d arrives (count = %d)\n", hour, min, s, cust_id, party_size);
    fflush(stdout);
    V(semid, SEM_MUTEX);

    /* Choose a waiter using round-robin (using M[2]) */
    P(semid, SEM_MUTEX);
    int waiter_id = shm[IDX_NEXT_WAITER];
    shm[IDX_NEXT_WAITER] = (shm[IDX_NEXT_WAITER] + 1) % NUM_WAITERS;
    /* Determine the chosen waiter’s area */
    int waiter_area;
    switch(waiter_id) {
        case 0: waiter_area = WAITER_U_START; break;
        case 1: waiter_area = WAITER_V_START; break;
        case 2: waiter_area = WAITER_W_START; break;
        case 3: waiter_area = WAITER_X_START; break;
        case 4: waiter_area = WAITER_Y_START; break;
        default: waiter_area = WAITER_U_START; break;
    }
    /* Place order details in waiter’s area: */
    int back = shm[waiter_area+3];
    shm[waiter_area+1]++;     // increase num of orders
    shm[back] = cust_id;
    shm[back+1] = party_size;
    back += 2;
    shm[waiter_area+3] = back;
    V(semid, SEM_MUTEX);

    /* Signal the waiter so that it can take the order */
    V(semid, SEM_WAITER_BASE + waiter_id);

    /* Wait for order-taking confirmation */
    P(semid, SEM_CUSTOMER_BASE + cust_id - 1);
    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s]        Customer %d: Order placed to Waiter %c\n", hour, min, s, cust_id, waiter_id+'U');
    fflush(stdout);
    V(semid, SEM_MUTEX);

    /* Wait for food served signal */
    P(semid, SEM_CUSTOMER_BASE + cust_id - 1);
    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s]            Customer %d gets food [Waiting time = %d]\n", hour, min, s, cust_id, shm[IDX_TIME] - arrival_time);
    fflush(stdout);
    V(semid, SEM_MUTEX);

    sim_delay(semid, shm, EATING_DELAY);

    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s]                Customer %d finishes eating and leaves\n", hour, min, s, cust_id);
    fflush(stdout);
    shm[IDX_TABLES]++;
    V(semid, SEM_MUTEX);
    exit(0);
}

int main() {
    sleep(2);  // wait for cook to initialize
    /* Attach to existing shared memory and semaphore set */
    key_t key_shm = ftok(FTOK_PATH, FTOK_PROJ_SHM);
    if(key_shm == -1) { perror("ftok"); exit(1); }
    shm_id = shmget(key_shm, SHM_INTS * sizeof(int), 0666);
    if(shm_id == -1) { perror("shmget"); exit(1); }
    shm = (int *) shmat(shm_id, NULL, 0);
    if(shm == (void*) -1) { perror("shmat"); exit(1); }

    key_t key_sem = ftok(FTOK_PATH, FTOK_PROJ_SEM);
    if(key_sem == -1) { perror("ftok sem"); exit(1); }
    int total_sems = SEM_CUSTOMER_BASE + MAX_CUSTOMERS;
    semid = semget(key_sem, total_sems, 0666);
    if(semid == -1) { perror("semget"); exit(1); }

    FILE *fp = fopen("customers.txt", "r");
    if(!fp) { perror("fopen customers.txt"); exit(1); }

    int cust_id, arrival_time, party_size;
    int pid;
    int prev_arrival = 0;
    int cnt = 0;
    while(fscanf(fp, "%d %d %d", &cust_id, &arrival_time, &party_size) == 3) {
        if(cust_id == -1) break;    // should never be executed
        /* Wait the difference in arrival times */
        cnt++;
        int diff = arrival_time - prev_arrival;
        if(diff > 0) {  // always satisfied
            sim_delay(semid, shm, diff);
        }
        prev_arrival = arrival_time;
        pid = fork();
        if(pid < 0) {
            perror("fork");
            exit(1);
        } else if(pid == 0) {
            cmain(cust_id, arrival_time, party_size, semid, shm);
            exit(0);
        }
    }
    fclose(fp);
    /* Parent waits for all customer processes */
    for(int i=0; i<cnt; i++) wait(NULL);
    
    V(semid, SEM_COOK);
    sleep(2);  // wait for everyone to finish
    /* Clean up IPC resources */
    shmdt(shm);
    shmctl(shm_id, IPC_RMID, NULL);
    semctl(semid, 0, IPC_RMID);
    return 0;
}