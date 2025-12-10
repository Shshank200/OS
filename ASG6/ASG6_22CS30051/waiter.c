#include "common.h"
char *waiter_spaces[] = {" ", "   ", "        ", "            ", "                "};
int semid, shm_id;
int *shm;

/* wmain: behavior of a waiter.
   Each waiter (with id 0–4) determines its shared memory area (see common.h).
   It waits on its own semaphore and then checks:
   - if offset 0 (“food ready”) is nonzero, then it serves food to that customer,
     resets the flag and signals the customer’s semaphore.
   - else if offset 1 (“new order”) is nonzero, it simulates order taking (1 minute delay),
     writes the order (waiter id, customer id, party size) into the cooking queue,
     resets the flag, signals the cook and signals the customer that order taking is complete.
   When no signal is pending and the simulated time is past CLOSE_TIME the waiter terminates. */
void wmain(int waiter_id, int semid, int *shm) {
    int min, hour;
    char* s = "am";
    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s] %sWaiter %c is ready\n", hour, min, s, waiter_spaces[waiter_id], waiter_id+'U');
    fflush(stdout);
    V(semid, SEM_MUTEX);

    int waiter_area;
    switch(waiter_id) {
        case 0: waiter_area = WAITER_U_START; break;
        case 1: waiter_area = WAITER_V_START; break;
        case 2: waiter_area = WAITER_W_START; break;
        case 3: waiter_area = WAITER_X_START; break;
        case 4: waiter_area = WAITER_Y_START; break;
        default: waiter_area = WAITER_U_START; break;
    }

    // initialize waiter queue
    P(semid, SEM_MUTEX);
    shm[waiter_area] = 0;    
    shm[waiter_area+1] = 0;     // initially num of orders is 0 
    shm[waiter_area+2] = waiter_area+4; 
    shm[waiter_area+3] = waiter_area+4;
    V(semid, SEM_MUTEX);

    while (1) {
        P(semid, SEM_WAITER_BASE + waiter_id);

        P(semid, SEM_MUTEX);
        if(shm[waiter_area] != 0) {
            /* Serve food */
            int cust_id = shm[waiter_area];
            V(semid, SEM_MUTEX);
            get_time(semid, shm, &hour, &min, &s);
            P(semid, SEM_MUTEX);
            printf("[%02d:%02d %s]%sWaiter %c: Serving food to customer %d\n", hour, min, s, waiter_spaces[waiter_id], waiter_id+'U', cust_id);
            fflush(stdout);
            shm[waiter_area] = 0;  // reset food-ready flag
            V(semid, SEM_MUTEX);
            /* Signal the customer that food is served */
            V(semid, SEM_CUSTOMER_BASE + cust_id - 1);
            P(semid, SEM_MUTEX);
                if(shm[IDX_TIME] > CLOSE_TIME && shm[waiter_area+1] == 0) {
                    V(semid, SEM_MUTEX);
                    break;
                }
            V(semid, SEM_MUTEX);
        }
        else if(shm[waiter_area+1] != 0) {
            /* Take order */
            shm[waiter_area+1]--;   // decrease num of orders
            int front = shm[waiter_area+2];
            int cust_id = shm[front];
            int party_size = shm[front+1];
            front += 2;
            shm[waiter_area+2] = front;
            V(semid, SEM_MUTEX);
            sim_delay(semid, shm, ORDER_DELAY);     // Taking Order
            get_time(semid, shm, &hour, &min, &s);
            P(semid, SEM_MUTEX);
            printf("[%02d:%02d %s]%sWaiter %c: Placing order for Customer %d (count = %d)\n", hour, min, s, waiter_spaces[waiter_id], waiter_id+'U', cust_id, party_size);
            fflush(stdout);
            /* Write order into cooking queue */
            int rear = shm[CQ_REAR];
            shm[rear]   = waiter_id;       // store waiter id (0-indexed)
            shm[rear+1] = cust_id;         // customer id
            /* Retrieve party size from our own area */
            shm[rear+2] = party_size;
            rear += 3;
            shm[CQ_REAR] = rear;
            V(semid, SEM_MUTEX);
            /* Signal cook that an order is pending */
            V(semid, SEM_COOK);
            /* Signal the customer that order taking is complete */
            V(semid, SEM_CUSTOMER_BASE + cust_id - 1);
        }
        else{
            if(shm[IDX_TIME] > CLOSE_TIME && shm[waiter_area+1] == 0) {
                V(semid, SEM_MUTEX);
                break;
            }
            V(semid, SEM_MUTEX);
        }
    }
    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    printf("[%02d:%02d %s]%sWaiter %c leaving (no more customer to serve)\n", hour, min, s, waiter_spaces[waiter_id], waiter_id+'U');
    fflush(stdout);
    V(semid, SEM_MUTEX);
    exit(0);
}

int main() {
    sleep(1);  // wait for cook to initialize
    /* Attach to the existing shared memory and semaphores */
    key_t key_shm = ftok(FTOK_PATH, FTOK_PROJ_SHM);
    if(key_shm == -1) { perror("ftok"); exit(1); }
    shm_id = shmget(key_shm, SHM_INTS * sizeof(int), 0666);
    if(shm_id == -1) { perror("shmget"); exit(1); }
    shm = (int *) shmat(shm_id, NULL, 0);
    if(shm == (void*) -1) { perror("shmat"); exit(1); }

    key_t key_sem = ftok(FTOK_PATH, FTOK_PROJ_SEM);
    if(key_sem == -1) { perror("ftok sem"); exit(1); }
    int total_sems = MAX_SEMAPHORES;
    semid = semget(key_sem, total_sems, 0666);
    if(semid == -1) { perror("semget"); exit(1); }

    /* Fork five waiter processes */
    pid_t pid;
    for (int i = 0; i < NUM_WAITERS; i++) {
        pid = fork();
        if(pid < 0) {
            perror("fork");
            exit(1);
        } else if(pid == 0) {
            wmain(i, semid, shm);
            exit(0);  // never reached
        }
    }
    /* Parent waits for all waiters */
    for (int i = 0; i < NUM_WAITERS; i++) {
        wait(NULL);
    }
    shmdt(shm);
    return 0;
}