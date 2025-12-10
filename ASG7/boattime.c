#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <unistd.h>
#include <stdbool.h>
#include <time.h>
 
/* --- Counting semaphore implementation --- */
typedef struct {
    int value;
    pthread_mutex_t mtx;
    pthread_cond_t cv;
}semaphore;
 
void P(semaphore *s) {
    pthread_mutex_lock(&s->mtx);
    s->value--;
    if (s->value < 0) {
        pthread_cond_wait(&s->cv, &s->mtx);
    }
    pthread_mutex_unlock(&s->mtx);
}
 
void V(semaphore *s) {
    pthread_mutex_lock(&s->mtx);
    s->value++;
    if (s->value <= 0) {
        pthread_cond_signal(&s->cv);    // this will wake up one of the waiting threads
    }
    pthread_mutex_unlock(&s->mtx);
}
 
 /* --- Global Variables and Shared Data --- */
int m, n;  // number of boats and visitors
semaphore boatSem = {0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};
semaphore riderSem = {0, PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER};

// Shared arrays for handshake between boat and visitor threads.
pthread_mutex_t bmtx = PTHREAD_MUTEX_INITIALIZER;
bool *BA;  // BA[i] is true when boat i is available for a ride
int  *BC;  // BC[i] holds the visitor id assigned to boat i (initially -1)
int  *BT;  // BT[i] holds the ride time for the visitor riding boat i

// A barrier per boat (used for handshake); reinitialized for each ride.
pthread_barrier_t *BB;

// End-of-session barrier: main thread waits here along with one boat thread
// that performs the last ride.
pthread_barrier_t EOS;

pthread_barrier_t rider_barrier;

// Global counter for finished visitors
int finished_visitors = 0;

// A flag to ensure that only one boat thread calls the EOS barrier.
int eos_called = 0;

int tm = 0;

// Scale factor: 1 "minute" is simulated as 100 ms = 100,000 microseconds.
#define SCALE 100000

/* get_time reads the current simulated time from shared memory. */
static void get_time(int *shm, int *hour, int *min) {
    pthread_mutex_lock(&bmtx);
    int t = tm;
    pthread_mutex_unlock(&bmtx);
    *hour = 11 + t / 60;
    *min = t % 60;
    if(*hour > 12) *hour -= 12;
}

static void sim_delay(int *shm, int delay) {
    int curr_time, new_time;
    pthread_mutex_lock(&bmtx);
    curr_time = tm;
    new_time = curr_time + delay;
    pthread_mutex_unlock(&bmtx);

    usleep(delay * SCALE);

    pthread_mutex_lock(&bmtx);
    if (new_time < tm) {
        printf("Warning: tm update failed (current: %d, attempted: %d)\n", tm, new_time);
    } else {
        tm = new_time;
    }
    pthread_mutex_unlock(&bmtx);
}

/* --- Visitor Thread Function ---
 * Each visitor:
  *  - Decides a random sightseeing time (vtime, between 30 and 120 minutes)
  *    and a ride time (rtime, between 15 and 60 minutes).
  *  - Sleeps for vtime (simulating sightseeing).
  *  - Signals its readiness (by V(boatSem)) and waits (P(riderSem)).
  *  - Then searches for an available boat (one with BA true and BC == -1).
  *  - Once found, it sets its id and ride time in the shared arrays,
  *    prints a message, and joins the handshake barrier.
  *  - After the barrier, it simulates the ride (usleep) and then prints "Leaving".
*/
void* visitor_thread(void* arg) {
    int id = *(int*)arg;
    free(arg);
    int vtime = (rand() % (120 - 30 + 1)) + 30;
    int rtime = (rand() % (60 - 15 + 1)) + 15;
    int hour, min;

    pthread_barrier_wait(&rider_barrier); // wait for all visitors to start at same time

    get_time(&tm, &hour, &min);
    printf("[%02d:%02d] Visitor %4d    Starts sightseeing for %3d minutes\n", hour, min, id, vtime);
    sim_delay(&tm, vtime);
    get_time(&tm, &hour, &min);
    printf("[%02d:%02d] Visitor %4d    Ready to ride a boat (ride time = %3d)\n", hour, min, id, rtime);

    // Signal the boat and wait
    V(&boatSem);
    P(&riderSem);

    // Search for an available boat in the shared arrays.
    int boat_index = -1;
    while (boat_index == -1) {      // visitor will find boat in first iteration only this loop is just for safety
        pthread_mutex_lock(&bmtx);
        for (int i = 0; i < m; i++) {
            if (BA[i] && BC[i] == -1) {
                BC[i] = id;
                BT[i] = rtime;
                boat_index = i;
                break;
            }
        }
        pthread_mutex_unlock(&bmtx);
        if (boat_index == -1) {
            usleep(1000); // small sleep (1 ms) before retrying
        }
    }
    get_time(&tm, &hour, &min);
    printf("[%02d:%02d] Visitor %4d    Finds boat %2d\n", hour, min, id, boat_index+1);

    /* This barrier is to ensure that boat waits untill rider has filled the info in shared array */
    pthread_barrier_wait(&BB[boat_index]);

    // Simulate the boat ride.
    sim_delay(&tm, rtime);
    
    // Increment the finished visitors counter.
    pthread_mutex_lock(&bmtx);
    finished_visitors++;
    pthread_mutex_unlock(&bmtx);

    /* This barrier is for ride time synchronization */
    pthread_barrier_wait(&BB[boat_index]);

    get_time(&tm, &hour, &min);
    printf("[%02d:%02d] Visitor %4d    Leaving\n", hour, min, id);

    return NULL;
}
 
 /* --- Boat Thread Function ---
  * Each boat repeatedly does the following:
  *  - Prepares to take a ride by setting BA[i] true and BC[i] to -1.
  *    It reinitializes its barrier (BB[i]) to count 2.
  *  - Prints "Ready" and signals the rider (V(riderSem)), then waits (P(boatSem)).
  *  - If woken up and all rider are finished, then exit
  *  - Otherwise, the boat waits on the handshake barrier for a rider to join.
  *  - After the barrier, it retrieves the rider id and ride time from the shared arrays,
  *    prints "Start of ride", simulates the ride, and then prints "End of ride".
  *  - After each ride, it checks whether all rider have finished; if so, it synchronizes
  *    with the main thread using the EOS barrier and exits.
  */
void* boat_thread(void* arg) {
    int id = *(int*)arg;
    free(arg);
    while (1) {
        int hour, min;
        get_time(&tm, &hour, &min);
        printf("[%02d:%02d] Boat %7d    Ready\n", hour, min, id+1);
        // Signal the rider and wait
        V(&riderSem);
        P(&boatSem);    // This signal can be from a rider or main thread

        // if signal by main thread then all visitors would be finished
        pthread_mutex_lock(&bmtx);
        if (finished_visitors >= n) {
            pthread_mutex_unlock(&bmtx);
            break;
        }
        pthread_mutex_unlock(&bmtx);

        /* else signal by a rider and thus wait for a rider to join
        Wait for a rider to join the barrier */
        /* Prepare handshake for a new ride */
        pthread_mutex_lock(&bmtx);
        BA[id] = true;
        BC[id] = -1;
        pthread_mutex_unlock(&bmtx);

        /* This barrier ensures that rider has filled info in shared array */
        pthread_barrier_wait(&BB[id]);

        pthread_mutex_lock(&bmtx);
        int visitor_id = BC[id];
        int ride_time  = BT[id];
        BA[id] = false;  // mark boat as no longer available
        pthread_mutex_unlock(&bmtx);

        get_time(&tm, &hour, &min);
        printf("[%02d:%02d] Boat %7d    Start of ride for visitor %2d\n", hour, min, id+1, visitor_id);
        /* This barrier is for ride time synchronization */
        pthread_barrier_wait(&BB[id]);
        get_time(&tm, &hour, &min);
        printf("[%02d:%02d] Boat %7d    End of ride for visitor %2d (ride time = %3d)\n", hour, min, id+1, visitor_id, ride_time);
        /* finished_visitors is incremented in visitor_thread after the ride */

        /* After finishing a ride, check if all visitors are done */
        pthread_mutex_lock(&bmtx);
        if (finished_visitors >= n && !eos_called) {
            eos_called = 1;
            pthread_mutex_unlock(&bmtx);
            pthread_barrier_wait(&EOS);
            break;
        }
        pthread_mutex_unlock(&bmtx);
    }
    return NULL;
}
 
 /* --- Main Function ---
  * - Reads m (boats) and n (visitors) from command-line arguments.
  * - Allocates and initializes semaphores, shared arrays, and barriers.
  * - Creates m boat threads and n visitor threads.
  * - Waits for all visitor threads to finish.
  * - Signals boat threads to unblock if they are waiting.
  * - Synchronizes with the one boat thread that calls EOS (the last ride) and then joins
  *   all threads before cleaning up.
  */
int main(int argc, char *argv[]) {
    if (argc != 3) {
        printf("Usage: %s <number_of_boats> <number_of_visitors>\n", argv[0]);
        exit(1);
    }
    m = atoi(argv[1]);
    n = atoi(argv[2]);
    if (m < 5 || m > 10 || n < 20 || n > 100) {
        printf("Invalid parameters: 5 <= m <= 10 and 20 <= n <= 100\n");
        exit(1);
    }
 
    srand(time(NULL));

    /* Allocate shared arrays and per-boat barriers */
    BA = malloc(m * sizeof(bool));
    BC = malloc(m * sizeof(int));
    BT = malloc(m * sizeof(int));
    BB = malloc(m * sizeof(pthread_barrier_t));
    for (int i = 0; i < m; i++) {
        BA[i] = false;
        BC[i] = -1;
        BT[i] = 0;
        pthread_barrier_init(&BB[i], NULL, 2);
    }

    /* Initialize the EOS barrier (for main thread and one boat thread) */
    pthread_barrier_init(&EOS, NULL, 2);

    /* Initialize the rider barrier */ 
    pthread_barrier_init(&rider_barrier, NULL, n);

    pthread_t boat_threads[m];
    pthread_t visitor_threads[n];

    /* Create boat threads */
    for (int i = 0; i < m; i++) {
        int *arg = malloc(sizeof(*arg));
        *arg = i;
        pthread_create(&boat_threads[i], NULL, boat_thread, arg);
    }

    /* Create visitor threads */
    for (int i = 0; i < n; i++) {
        int *arg = malloc(sizeof(*arg));
        *arg = i+1; // Visitor IDs start from 1
        pthread_create(&visitor_threads[i], NULL, visitor_thread, arg);
    }

    /* Main thread now waits on the EOS barrier to synchronize with the boat thread
       that finishes the last ride. */
       pthread_barrier_wait(&EOS);

    /* At this point all visitors are done.
       Signal boatSem to unblock any waiting boat threads. */
    for (int i = 0; i < m; i++) {
        V(&boatSem);
    }

    sleep(1);  // wait for boat threads to finish

    /* Cleanup resources */
    for (int i = 0; i < m; i++) {
        pthread_barrier_destroy(&BB[i]);
    }
    free(BA);
    free(BC);
    free(BT);
    free(BB);
    pthread_barrier_destroy(&EOS);
    pthread_mutex_destroy(&bmtx);
    pthread_mutex_destroy(&boatSem.mtx);
    pthread_cond_destroy(&boatSem.cv);
    pthread_mutex_destroy(&riderSem.mtx);
    pthread_cond_destroy(&riderSem.cv);

    return 0;
}
