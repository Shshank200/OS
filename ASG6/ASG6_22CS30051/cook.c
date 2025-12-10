#include "common.h"
int semid, shm_id;
int *shm;

/* cmain: behavior of a cook.
   The cook waits on SEM_COOK, then (under mutex) removes the first order (a triplet)
   from the cooking queue. It then simulates cooking (delay = 5 * party_size),
   and notifies the appropriate waiter by writing the customer id into the waiter’s area
   and signaling that waiter’s semaphore. */
   void cmain(int cook_id, int semid, int *shm) {
    int min, hour;
    char* s = "am";
    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    if(cook_id==0) printf("[%02d:%02d %s] Cook C is ready\n", hour, min, s);
    else printf("[%02d:%02d %s]    Cook D is ready\n", hour, min, s);
    fflush(stdout);
    V(semid, SEM_MUTEX);
    while (1) {
        P(semid, SEM_COOK);

        P(semid, SEM_MUTEX);
        int front = shm[CQ_FRONT];
        int rear  = shm[CQ_REAR];
        /* Get the order (three integers: waiter_id, customer_id, party_size) */
        /* If queue is empty and time has reached closing, exit */
        if(front == rear && shm[IDX_TIME] > CLOSE_TIME) {
            V(semid, SEM_MUTEX);
            break;
        }
        int waiter_id = shm[front];      // waiter id (0–4)
        int customer_id = shm[front+1];
        int party_size = shm[front+2];
        front += 3;
        shm[CQ_FRONT] = front;
        V(semid, SEM_MUTEX);

        get_time(semid, shm, &hour, &min, &s);
        P(semid, SEM_MUTEX);
        if(cook_id==0) printf("[%02d:%02d %s] Cook C: Preparing order (Waiter %c, Customer %d, Count %d)\n", hour, min, s, waiter_id+'U', customer_id, party_size);
        else printf("[%02d:%02d %s]    Cook D: Preparing order (Waiter %c, Customer %d, Count %d)\n", hour, min, s, waiter_id+'U', customer_id, party_size);
        fflush(stdout);
        V(semid, SEM_MUTEX);

        int cook_time = party_size * COOKING_MINUTES_PER_PERSON;
        sim_delay(semid, shm, cook_time);

        get_time(semid, shm, &hour, &min, &s);
        P(semid, SEM_MUTEX);
        if(cook_id==0) printf("[%02d:%02d %s] Cook C: Prepared order (Waiter %c, Customer %d, Count %d)\n", hour, min, s, waiter_id+'U', customer_id, party_size);
        else printf("[%02d:%02d %s]    Cook D: Prepared order (Waiter %c, Customer %d, Count %d)\n", hour, min, s, waiter_id+'U', customer_id, party_size);
        fflush(stdout);
        V(semid, SEM_MUTEX);

        /* Notify the appropriate waiter.
           Map waiter_id (0–4) to its shared area. */
        int waiter_area;
        switch(waiter_id) {
            case 0: waiter_area = WAITER_U_START; break;
            case 1: waiter_area = WAITER_V_START; break;
            case 2: waiter_area = WAITER_W_START; break;
            case 3: waiter_area = WAITER_X_START; break;
            case 4: waiter_area = WAITER_Y_START; break;
            default: waiter_area = WAITER_U_START; break;
        }
        P(semid, SEM_MUTEX);
        shm[waiter_area] = customer_id;  // set “food ready” flag to customer id
        V(semid, SEM_MUTEX);

        /* Signal the waiter so that it can serve the food */
        V(semid, SEM_WAITER_BASE + waiter_id);
        P(semid, SEM_MUTEX);
        front = shm[CQ_FRONT];
        rear  = shm[CQ_REAR];
        /* If queue is empty and time has reached closing, exit */
        if(front == rear && shm[IDX_TIME] > CLOSE_TIME) {
            V(semid, SEM_MUTEX);
            break;
        }
        V(semid, SEM_MUTEX);
    }

    get_time(semid, shm, &hour, &min, &s);
    P(semid, SEM_MUTEX);
    if(cook_id==0) printf("[%02d:%02d %s] Cook C: leaving\n", hour, min, s);
    else printf("[%02d:%02d %s]    Cook D: leaving\n", hour, min, s);
    fflush(stdout);
    V(semid, SEM_MUTEX);

    /* Wake up all waiters so that they can check for termination */
    P(semid, SEM_MUTEX);
    if(shm[IDX_COOKS] == 1){
        for (int i = 0; i < NUM_WAITERS; i++) {
            V(semid, SEM_WAITER_BASE + i);
        }
    }
    else{
        V(semid, SEM_COOK);
    }
    shm[IDX_COOKS]--;
    V(semid, SEM_MUTEX);
    exit(0);
}

int main() {
    /* Create shared memory */
    key_t key_shm = ftok(FTOK_PATH, FTOK_PROJ_SHM);
    if(key_shm == -1) { perror("ftok"); exit(1); }

     /* Check and remove existing shared memory */
     int existing_shm_id = shmget(key_shm, SHM_INTS * sizeof(int), 0666);
    if (existing_shm_id != -1) {
        shmctl(existing_shm_id, IPC_RMID, NULL);
    }

    shm_id = shmget(key_shm, SHM_INTS * sizeof(int), IPC_CREAT | 0666);
    if(shm_id == -1) { perror("shmget"); exit(1); }

    shm = (int *) shmat(shm_id, NULL, 0);
    if(shm == (void*) -1) { perror("shmat"); exit(1); }

    /* Initialize shared memory globals */
    shm[IDX_TIME] = 0;
    shm[IDX_TABLES] = 10;
    shm[IDX_NEXT_WAITER] = 0;
    /* Initialize cooking queue indices */
    shm[CQ_FRONT] = CQ_DATA_START;
    shm[CQ_REAR]  = CQ_DATA_START;

    shm[IDX_COOKS] = 2;

    /* Create semaphore set */
    int total_sems = MAX_SEMAPHORES;  // 7 + 200 = 207 semaphores
    key_t key_sem = ftok(FTOK_PATH, FTOK_PROJ_SEM);
    if(key_sem == -1) { perror("ftok sem"); exit(1); }

    /* Check and remove existing semaphore */
    int existing_sem_id = semget(key_sem, MAX_SEMAPHORES, 0666);
    if (existing_sem_id != -1) {
        semctl(existing_sem_id, 0, IPC_RMID);
    }

    semid = semget(key_sem, total_sems, IPC_CREAT | 0666);
    if(semid == -1) { perror("semget"); exit(1); }

    /* Initialize all semaphores to 0 except SEM_MUTEX */
    unsigned short sem_init_vals[MAX_SEMAPHORES];
    for (int i = 0; i < total_sems; i++) {
        sem_init_vals[i] = 0;
    }
    sem_init_vals[SEM_MUTEX] = 1;  // mutex starts at 1

    union semun arg;
    arg.array = sem_init_vals;
    if(semctl(semid, 0, SETALL, arg) == -1) {
        perror("semctl SETALL");
        exit(1);
    }

    /* Fork two cook processes */
    int pid;
    for (int i = 0; i < 2; i++) {
        pid = fork();
        if(pid < 0) {
            perror("fork");
            exit(1);
        } else if(pid == 0) {
            /* Child process: cook process */
            cmain(i, semid, shm);
            exit(0);  // never reached
        }
    }
    /* Parent waits for both cooks */
    for (int i = 0; i < 2; i++) {
        wait(NULL);
    }

    shmdt(shm);
    return 0;
}