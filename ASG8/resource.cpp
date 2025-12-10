/*
  resource.c
  CS39002 OPERATING SYSTEMS LABORATORY – LAB ASSIGNMENT 8
  Spring 2025

  Simulation of deadlock avoidance using the banker’s algorithm.
  When compiled with -D_DLAVOID the master thread enforces deadlock avoidance.
  
  Compile as:
    gcc -Wall -o resource -pthread resource.c
  or, to avoid deadlocks:
    gcc -Wall -D_DLAVOID -o resource_nodeadlock -pthread resource.c

  The program expects an "input" subdirectory containing:
    - system.txt : first two numbers are m (resource types) and n (threads),
                   followed by m integers for total instances.
    - thread00.txt, thread01.txt, …, thread(n-1).txt : each thread’s maximum needs
                   (first line) and then several lines with:
                       DELAY R1 R2 ... Rm
                   or a quit line of the form:
                       DELAY Q
                   (A positive value means request additional resource(s);
                    a negative value means release; 0 means no change.)
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
#include<bits/stdc++.h>

using namespace std;

#define sz(x) ((int)(x).size())
#define SCALE 10000

// Global configuration
int m, n;           // number of resource types and threads
int *AVAILABLE;     // available instances for each resource

// Matrices for each thread (n x m)
int **ALLOC;        // current allocation for each thread
int **NEED;         // remaining need for each thread

int* req;           // size m+1 request vector (last entry is 1 for quit request)
int thread_id;      // thread id for the current request

queue<vector<int>> request_queue;

// Synchronization primitives
pthread_mutex_t rmtx;    // mutex for access to global_request
pthread_mutex_t pmtx;    // mutex for printing
// Barrier for beginning of simulation (n user threads + master thread)
pthread_barrier_t BOS;
// Barrier for synchronizing a resource request (always 2 parties: master and a user thread)
pthread_barrier_t REQB;
// Each user thread has its own ACK barrier (initialized to 2)
pthread_barrier_t *ACKB;

// Each user thread waiting for an ADDITIONAL request is blocked on its condition variable.
pthread_cond_t *cvar;
pthread_mutex_t *cmtx;   // one mutex per condition variable
vector<bool> granted;  // one flag per condition variable

// Function prototypes
void *user_thread(void *arg);
int bankers_algo(int tid, int *req);

//
// Banker's algorithm safety check: simulate granting an additional request for thread 'tid'.
// Returns 1 if safe, 0 if not safe.
int bankers_algo(int tid, int *req) {
    // Create copies of the available vector, and simulate the effect for thread tid.
    int *work = (int*)malloc(m * sizeof(int));
    if (!work) { perror("malloc"); exit(1); }
    for (int j = 0; j < m; j++)
        work[j] = AVAILABLE[j] - req[j];  // simulate using req

    // Simulate new allocation and new need for thread tid.
    int *new_alloc = (int*)malloc(m * sizeof(int));
    int *new_need  = (int*)malloc(m * sizeof(int));
    if (!new_alloc || !new_need) { perror("malloc"); exit(1); }
    for (int j = 0; j < m; j++) {
        new_alloc[j] = ALLOC[tid][j] + req[j];
        new_need[j]  = NEED[tid][j] - req[j];
    }

    // Finish flags for each thread. A thread is marked finished if its need is 0.
    int *finish = (int*)malloc(n * sizeof(int));
    if (!finish) { perror("malloc"); exit(1); }
    for (int i = 0; i < n; i++) {
        int done = 1;
        if (i == tid) {
            for (int j = 0; j < m; j++) {
                if (new_need[j] > 0) { done = 0; break; }
            }
        } else {
            for (int j = 0; j < m; j++) {
                if (NEED[i][j] > 0) { done = 0; break; }
            }
        }
        finish[i] = done;
    }

    int progress;
    do {
        progress = 0;
        for (int i = 0; i < n; i++) {
            if (!finish[i]) {
                int canFinish = 1;
                for (int j = 0; j < m; j++) {
                    int need_ij = (i == tid) ? new_need[j] : NEED[i][j];
                    if (need_ij > work[j]) { canFinish = 0; break; }
                }
                if (canFinish) {
                    // Simulate that thread i finishes and releases its allocation.
                    for (int j = 0; j < m; j++) {
                        int alloc_ij = (i == tid) ? new_alloc[j] : ALLOC[i][j];
                        work[j] += alloc_ij;
                    }
                    finish[i] = 1;
                    progress = 1;
                }
            }
        }
    } while (progress);

    int safe = 1;
    for (int i = 0; i < n; i++) {
        if (!finish[i]) { safe = 0; break; }
    }

    free(work);
    free(new_alloc);
    free(new_need);
    free(finish);
    return safe;
}

//
// User thread function: reads its input file, initializes its matrices,
// and for each request line (or quit line) waits for the delay then sends a request
// to the master thread using the shared global_request (with proper handshaking).
void *user_thread(void *arg) {
    int tid = *(int *)arg;
    char filename[100];
    if(tid < 10) sprintf(filename, "input/thread0%d.txt", tid);
    else sprintf(filename, "input/thread%d.txt", tid);
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        perror("fopen thread file");
        exit(1);
    }

    // First line: maximum needs for this thread. Already read in main.
    fgets(filename, sizeof(filename), fp);

    // Wait until all threads (including master) are ready.
    pthread_barrier_wait(&BOS);

    char line[256];
    char all_requests[20][256];
    int line_number = 0;
    while (fgets(line, sizeof(line), fp) != NULL) {
        strcpy(all_requests[line_number], line);
        line_number++;
    }
    fclose(fp);

    line_number = 0;

    while (1) {
        char *line = all_requests[line_number];
        line_number++;
        vector<int> req_vector(m);
        int delay, additional = 0;
        char type;
        vector<int> vec;

        std::istringstream iss(line);
        std::string token;
        
        while (iss >> token) {
            char* end;
            long num = std::strtol(token.c_str(), &end, 10);
            if (*end == '\0') {
                // The entire token was a valid number.
                vec.push_back(static_cast<int>(num));
            } else {
                // Token is not a number (e.g., 'R' or 'Q'); store its ASCII value.
                vec.push_back(static_cast<int>(token[0]));
            }
        }

        delay = vec[0];
        type = vec[1];
        for(int i = 2; i < sz(vec); i++){
            req_vector[i-2] = vec[i];
        }

        // Simulate the delay.
        usleep(delay * SCALE);

        // Post the request to the master thread.
        pthread_mutex_lock(&rmtx);
        if(type == 'R'){
            req = (int*)malloc((m+1) * sizeof(int));
            if (!req) { perror("malloc"); exit(1); }
            for (int j = 0; j < m; j++) {
                req[j] = req_vector[j];
                if(req[j] > 0) additional = 1;
            }
            req[m] = 0;     // not a quit request
            thread_id = tid;
            if(additional){
                pthread_mutex_lock(&pmtx);
                printf("    Thread %d sends resource request: type = ADDITIONAL\n", tid);
                fflush(stdout);
                pthread_mutex_unlock(&pmtx);
            }
            else{
                pthread_mutex_lock(&pmtx);
                printf("    Thread %d sends resource request: type = RELEASE\n", tid);
                fflush(stdout);
                pthread_mutex_unlock(&pmtx);
            }
        }
        else{
            req = (int*)malloc((m+1) * sizeof(int));
            if (!req) { perror("malloc"); exit(1); }
            req[m] = 1;     // quit request
            thread_id = tid;
        }
        pthread_barrier_wait(&REQB);

        // Then wait on ACKB so that master has copied the request.
        pthread_barrier_wait(&ACKB[tid]);
        pthread_mutex_unlock(&rmtx);

        // For an ADDITIONAL request (non-quitting) the thread waits on its condition variable.
        if (additional) {
            pthread_mutex_lock(&cmtx[tid]);
            while (!granted[tid]) {
                pthread_cond_wait(&cvar[tid], &cmtx[tid]);
            }
            pthread_mutex_unlock(&cmtx[tid]);

            pthread_mutex_lock(&pmtx);
            printf("    Thread %d is granted its last resource request\n", tid);
            fflush(stdout);
            pthread_mutex_unlock(&pmtx);
        }
        else{
            pthread_mutex_lock(&pmtx);
            printf("    Thread %d is done with its resource release request\n", tid);
            fflush(stdout);
            if(type == 'Q'){
                printf("Thread %d going to quit\n", tid);
                fflush(stdout);
                pthread_mutex_unlock(&pmtx);
                break;
            }
            pthread_mutex_unlock(&pmtx);
        }
        // For RELEASE-only requests the thread does not wait.
    }
    pthread_exit(NULL);
}

//
// Main: reads system configuration from input/system.txt,
// initializes global structures and synchronization primitives,
// creates the master thread and user threads, and waits for them to finish.
int main() {
    FILE *fp = fopen("input/system.txt", "r");
    if (!fp) {
        perror("fopen system.txt");
        exit(1);
    }
    // Read m and n then m resource counts.
    fscanf(fp, "%d %d", &m, &n);
    AVAILABLE = (int*)malloc(m * sizeof(int));
    if (!AVAILABLE) { perror("malloc"); exit(1); }
    for (int j = 0; j < m; j++) {
        fscanf(fp, "%d", &AVAILABLE[j]);
    }
    fclose(fp);

    granted.resize(n, false);

    // Allocate matrices for n threads.
    ALLOC = (int**)malloc(n * sizeof(int *));
    NEED = (int**)malloc(n * sizeof(int *));
    if (!ALLOC || !NEED) { perror("malloc"); exit(1); }
    for (int i = 0; i < n; i++) {
        ALLOC[i] = (int*)calloc(m, sizeof(int));
        NEED[i] = (int*)calloc(m, sizeof(int));
        if (!ALLOC[i] || !NEED[i]) { perror("calloc"); exit(1); }
    }

    for(int i = 0; i < n; i++){
        char name[20];
        if(i < 10) snprintf(name, sizeof(name), "input/thread0%d.txt", i);
        else snprintf(name, sizeof(name), "input/thread%d.txt", i);
        fp = fopen(name, "r");
        for(int j = 0; j < m; j++){
            fscanf(fp, "%d", &NEED[i][j]);
            ALLOC[i][j] = 0;
        }
    }
    

    // Initialize synchronization primitives.
    pthread_mutex_init(&rmtx, NULL);
    pthread_mutex_init(&pmtx, NULL);
    pthread_barrier_init(&BOS, NULL, n + 1);
    pthread_barrier_init(&REQB, NULL, 2);
    ACKB = (pthread_barrier_t*)malloc(n * sizeof(pthread_barrier_t));
    for (int i = 0; i < n; i++) {
        pthread_barrier_init(&ACKB[i], NULL, 2);
    }
    cvar = (pthread_cond_t*)malloc(n * sizeof(pthread_cond_t));
    cmtx = (pthread_mutex_t*)malloc(n * sizeof(pthread_mutex_t));
    for (int i = 0; i < n; i++) {
        pthread_cond_init(&cvar[i], NULL);
        pthread_mutex_init(&cmtx[i], NULL);
    }

    // Create user threads.
    pthread_t *user_threads = (pthread_t*)malloc(n * sizeof(pthread_t));
    int *thread_ids = (int*)malloc(n * sizeof(int));
    for (int i = 0; i < n; i++) {
        thread_ids[i] = i;
        pthread_create(&user_threads[i], NULL, user_thread, &thread_ids[i]);
        pthread_mutex_lock(&pmtx);
        printf("    Thread %d born\n", i);
        fflush(stdout);
        pthread_mutex_unlock(&pmtx);
    }

    set<int> available_threads;
    for(int i = 0; i < n; i++){
        available_threads.insert(i);
    }
    // Wait at the beginning-of-session barrier.
    pthread_barrier_wait(&BOS);

    while (1) {
        // Wait for a resource request from some user thread.
        pthread_barrier_wait(&REQB);

        // Determine type: if any entry in req_local > 0 then ADDITIONAL, else RELEASE.
        int additional = 0;
        for (int j = 0; j < m; j++) {
            if(req[m]) req[j] = -ALLOC[thread_id][j];       // Quit request
            if (req[j] > 0) { 
                additional = 1; 
                break; 
            }
        }

        if (additional) {
            // Process any negative (release) components immediately.
            for (int j = 0; j < m; j++) {
                if (req[j] < 0) {   // releasing
                    int rel = -req[j];
                    AVAILABLE[j] += rel;
                    ALLOC[thread_id][j] -= rel;
                    NEED[thread_id][j] += rel;
                    req[j] = 0;
                }
            }
            vector<int> request(m+1);
            request[0] = thread_id;
            for(int i = 0; i < m; i++){
                request[i+1] = req[i];
            }
            request_queue.push(request);
            granted[thread_id] = 0;

            // The requesting thread is blocked on its condition variable and will be signaled later.
        }
        else {
            // For a RELEASE request (including quit requests) update AVAILABLE.
            for (int j = 0; j < m; j++) {
                int rel = -req[j];
                AVAILABLE[j] += rel;
                ALLOC[thread_id][j] -= rel;
                NEED[thread_id][j] += rel;
            }
            // (For a quit request the user thread will be exiting.)
            if(req[m] == 1){    // quit request
                available_threads.erase(thread_id);
                pthread_mutex_lock(&pmtx);
                printf("%d threads left: ", sz(available_threads));
                for(auto it = available_threads.begin(); it != available_threads.end(); it++){
                    printf("%d ", *it);
                }
                printf("\n");
                fflush(stdout); 
                printf("Available resources: ");
                fflush(stdout);
                for(int i = 0; i < m; i++){
                    printf("%d ", AVAILABLE[i]);
                    fflush(stdout);
                }
                printf("\n");
                fflush(stdout);
                printf("Master thread releases resources of thread %d\n", thread_id);
                fflush(stdout);
                pthread_mutex_unlock(&pmtx);
            }
        }
        free(req);
        req = NULL;

        pthread_mutex_lock(&pmtx);
        printf("Master thread stores resource request of thread %d\n", thread_id);
        fflush(stdout);
        printf("        Waiting threads: ");
        fflush(stdout);
        queue<vector<int>> tmp = request_queue;
        while(sz(tmp) > 0){
            printf("%d ", tmp.front()[0]);
            fflush(stdout);
            tmp.pop();
        }
        printf("\n");
        fflush(stdout);
        pthread_mutex_unlock(&pmtx);

        // Signal the ACK barrier for that thread.
        pthread_barrier_wait(&ACKB[thread_id]);

        pthread_mutex_lock(&pmtx);
        printf("Master thread tries to grant pending requests\n");
        pthread_mutex_unlock(&pmtx);
        fflush(stdout);
        // Now, check the request_queue and try to grant any request (FIFO order).
        if(sz(available_threads) > 0) {
            queue<vector<int>> temp_queue;
            while(sz(request_queue) > 0) { 
                vector<int> request = request_queue.front();
                request_queue.pop();
                int tid = request[0];
                int *local_req = (int*)malloc(m * sizeof(int));
                for(int j = 0; j < m; j++){
                    local_req[j] = request[j+1];
                }
                // Check if the request can be granted.
                int canGrant = 1;
                for (int j = 0; j < m; j++) {
                    if (local_req[j] > NEED[tid][j] || local_req[j] > AVAILABLE[j]) {
                        canGrant = 0;
                        break;
                    }
                }
#ifdef _DLAVOID
                // If deadlock avoidance is enforced, run banker's algorithm.
                if (canGrant && !bankers_algo(tid, local_req))
                    canGrant = 0;
#endif
                if (canGrant) {
                    // Grant the request.
                    for (int j = 0; j < m; j++) {
                        AVAILABLE[j] -= local_req[j];
                        ALLOC[tid][j] += local_req[j];
                        NEED[tid][j] -= local_req[j];
                    }
                    // Signal the requesting thread's condition variable.
                    pthread_mutex_lock(&pmtx);
                    printf("Master thread grants resource request for thread %d\n", tid);
                    fflush(stdout);
                    pthread_mutex_unlock(&pmtx);
                    pthread_mutex_lock(&cmtx[tid]);
                    granted[tid] = 1;
                    pthread_cond_signal(&cvar[tid]);
                    pthread_mutex_unlock(&cmtx[tid]);
                } else {
                    pthread_mutex_lock(&pmtx);
                    printf("    +++ Insufficient resources to grant request of thread %d\n", tid);
                    fflush(stdout);
                    pthread_mutex_unlock(&pmtx);
                    // Re-queue the request.
                    temp_queue.push(request);
                }
            }
            request_queue = temp_queue;
        }
        else break;         // all threads have quit

        pthread_mutex_lock(&pmtx);
        tmp = request_queue;
        printf("        Waiting threads: ");
        fflush(stdout);
        while(sz(tmp) > 0){
            vector<int> req = tmp.front();
            tmp.pop();
            printf("%d ", req[0]);
            fflush(stdout);
        }
        printf("\n");
        fflush(stdout);
        pthread_mutex_unlock(&pmtx);
    }

    // Wait for all user threads to finish.
    for (int i = 0; i < n; i++) {
        pthread_join(user_threads[i], NULL);
    }

    // Cleanup: free allocated memory and destroy synchronization objects.
    for (int i = 0; i < n; i++) {
        free(ALLOC[i]); free(NEED[i]);
        pthread_barrier_destroy(&ACKB[i]);
        pthread_cond_destroy(&cvar[i]);
        pthread_mutex_destroy(&cmtx[i]);
    }
    free(ALLOC); free(NEED);
    free(AVAILABLE);
    free(ACKB); free(cvar); free(cmtx);
    free(user_threads); free(thread_ids);
    pthread_barrier_destroy(&BOS);
    pthread_barrier_destroy(&REQB);
    pthread_mutex_destroy(&rmtx);
    pthread_mutex_destroy(&pmtx);

    return 0;
}
