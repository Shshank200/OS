#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define MAX_QUEUE_SIZE 300
#define MAX_HEAP_SIZE 300
#define MAX_BURSTS 300
#define MAX_PROCESSES 300

#define print(x) printf("%s\n", x);

int q;       // Time Quantum
bool is_CPU_free;
int flag = 0;

void initialize_flag() {
#ifdef VERBOSE
    flag = 1; // Set the flag if VERBOSE is defined
#endif
}

int min(int a, int b){
    if(a<b) return a;
    return b;
}

int max(int a, int b){
    if(a>b) return a;
    return b;
}

typedef struct {
    int duration;
    int isCPU; // 1 for CPU burst, 0 for IO burst
} Burst;

typedef struct ProcessInfo{
    int id;                   // Process ID
    int arrivalTime;          // Arrival time of the process
    Burst bursts[MAX_BURSTS]; // Array of bursts
    int burstCount;           // Total number of bursts
    int currentBurstIndex;    // Current burst being executed
    int type;                 // Type of event (0: arrival, 1: CPU timeout, 2: IO completion, 3: CPU Burst end)
    int time;                 // Time of the event
    int left;                  // Current CPU Burst left
    int tot;                  // Total time taken by the process
} ProcessInfo;

typedef struct Queue {
    int *data;       // Array to store queue elements
    int front;       // Index of the front element
    int rear;        // Index of the rear element
    int capacity;    // Maximum size of the queue
    int size;        // Current number of elements in the queue
} Queue;

// Initialize the queue
void init(Queue *q, int capacity) {
    q->data = (int *)malloc(capacity * sizeof(int));
    q->front = 0;
    q->rear = -1;
    q->capacity = capacity;
    q->size = 0;
}

// Enqueue an element (add to the rear of the queue)
void enqueue(Queue *q, int processIndex) {
    if (q->size == q->capacity) {
        printf("Queue is full! Cannot enqueue %d.\n", processIndex);
        return;
    }
    q->rear = (q->rear + 1) % q->capacity; // Wrap around rear
    q->data[q->rear] = processIndex;
    q->size++;
}

// Dequeue an element (remove from the front of the queue)
int dequeue(Queue *q) {
    if (q->size == 0) {
        printf("Queue is empty! Cannot dequeue.\n");
        return -1; // Return -1 to indicate error
    }
    int frontElement = q->data[q->front];
    q->front = (q->front + 1) % q->capacity; // Wrap around front
    q->size--;
    return frontElement;
}

// Get the element at the front of the queue
int front(Queue *q) {
    if (q->size == 0) {
        printf("Queue is empty! No front element.\n");
        return -1; // Return -1 to indicate error
    }
    return q->data[q->front];
}

// Check if the queue is empty
bool isempty(Queue *q) {
    return q->size == 0;
}

// Get the size of the queue
int size(Queue *q) {
    return q->size;
}

// Free allocated memory for the queue
void freeQueue(Queue *q) {
    free(q->data);
    q->data = NULL;
}

void print_queue(Queue *q){
    int i;
    for(i=0;i<q->size;i++){
        int idx = (q->front+i) % q->capacity;
        printf("%d ", q->data[idx]);
    }
    printf("\n");
}

typedef struct MinHeap {
    int *data;    // Array to store heap elements
    int size;       // Current size of the heap
} MinHeap;

// Initialize the heap
void initHeap(MinHeap *heap) {
    heap->data = (int *)malloc(MAX_HEAP_SIZE * sizeof(int));
    heap->size = 0;
}

// Swap two events
void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

int compareEvents(int idx1, int idx2, ProcessInfo processInfoArray[]) {
    if (processInfoArray[idx1].time != processInfoArray[idx2].time) {
        return processInfoArray[idx1].time < processInfoArray[idx2].time;
    }
    if ((processInfoArray[idx1].type == 0 || processInfoArray[idx1].type == 2) &&
        (processInfoArray[idx2].type == 1 || processInfoArray[idx2].type == 3)) {
        return 1; // Higher priority for Arrival/IO Completion
    }
    if ((processInfoArray[idx2].type == 0 || processInfoArray[idx2].type == 2) &&
        (processInfoArray[idx1].type == 1 || processInfoArray[idx1].type == 3)) {
        return 0; // Lower priority for Timeout/CPU Burst End
    }
    return processInfoArray[idx1].id < processInfoArray[idx2].id; // Tie-breaker by ID
}


void heapifyDown(MinHeap *heap, int idx, ProcessInfo processInfoArray[]) {
    int smallest = idx;
    int left = 2 * idx + 1;
    int right = 2 * idx + 2;

    if (left < heap->size && compareEvents(heap->data[left], heap->data[smallest], processInfoArray)) {
        smallest = left;
    }
    if (right < heap->size && compareEvents(heap->data[right], heap->data[smallest], processInfoArray)) {
        smallest = right;
    }

    if (smallest != idx) {
        swap(&heap->data[idx], &heap->data[smallest]);
        heapifyDown(heap, smallest, processInfoArray);
    }
}

void heapifyUp(MinHeap *heap, int idx, ProcessInfo processInfoArray[]) {
    int parent = (idx - 1) / 2;
    if (idx > 0 && compareEvents(heap->data[idx], heap->data[parent], processInfoArray)) {
        swap(&heap->data[idx], &heap->data[parent]);
        heapifyUp(heap, parent, processInfoArray);
    }
}


// Insert an event into the heap
void insert(MinHeap *heap, int idx, ProcessInfo processInfoArray []) {
    if (heap->size >= MAX_HEAP_SIZE) {
        printf("Heap overflow! Cannot insert event.\n");
        return;
    }

    // Event newEvent = {time, processID, type};
    heap->data[heap->size] = idx;
    heap->size++;
    heapifyUp(heap, heap->size - 1, processInfoArray);
}

// Extract the minimum element (event) from the heap
int extractMin(MinHeap *heap, ProcessInfo processInfoArray []) {
    if (heap->size == 0) {
        printf("Heap underflow! No events to extract.\n");
        return -1; // Return an invalid event
    }

    int minEvent = heap->data[0];
    heap->data[0] = heap->data[heap->size - 1];
    heap->size--;
    heapifyDown(heap, 0, processInfoArray);
    return minEvent;
}


void print_heap(MinHeap *heap){
    int t = heap->size;
    printf("heap size = %d\n", t);
    int i;
    for(i=0;i<t;i++){printf("%d ", heap->data[i]);}
    printf("\n");
}

// Check if the heap is empty
bool isEmpty(MinHeap *heap) {
    return heap->size == 0;
}

// Free the allocated memory for the heap
void freeHeap(MinHeap *heap) {
    free(heap->data);
    heap->data = NULL;
}

// Function to read the input file and populate the process-info array
int readProcessInfo(const char *fileName, ProcessInfo processInfoArray[]) {
    FILE *file = fopen(fileName, "r");
    if (!file) {
        perror("Error opening file");
        return -1;
    }

    int processCount = 0;
    int n;
    fscanf(file, "%d", &n); // Read the number of processes
    while (!feof(file)) {
        ProcessInfo process;
        process.burstCount = 0;
        process.currentBurstIndex = 0;
        process.type = 0;

        if (fscanf(file, "%d %d", &process.id, &process.arrivalTime) != 2) {
            break; // Stop reading if there are no more processes
        }
        process.time = process.arrivalTime;
        process.type = 0;
        process.tot = 0;
        int burstDuration;
        while (fscanf(file, "%d", &burstDuration) == 1) {
            if (burstDuration == -1) break; // End of bursts for this process

            Burst burst;
            burst.duration = burstDuration;
            process.tot += burstDuration;
            burst.isCPU = (process.burstCount % 2 == 0); // Alternates between CPU and IO bursts
            process.bursts[process.burstCount++] = burst;
        }
        process.left = process.bursts[0].duration;
        processInfoArray[processCount++] = process;
    }

    fclose(file);
    return processCount;
}

// Function to print the process-info array (for debugging purposes)
void printProcessInfo(ProcessInfo processInfoArray[], int processCount) {
    for (int i = 0; i < processCount; i++) {
        printf("Process ID: %d, Arrival Time: %d\nBursts:", processInfoArray[i].id, processInfoArray[i].arrivalTime);
        for (int j = 0; j < processInfoArray[i].burstCount; j++) {
            printf(" %s:%d", processInfoArray[i].bursts[j].isCPU ? "CPU" : "IO", processInfoArray[i].bursts[j].duration);
        }
        printf("\n\n");
    }
}

void reschedule(Queue *readyQueue, ProcessInfo processInfoArray[], MinHeap *eventQueue, int q, int cur_time){
    is_CPU_free = 0;
    int idx = dequeue(readyQueue);
    int t = min(q, processInfoArray[idx].left);
    processInfoArray[idx].left -= t;
    if(processInfoArray[idx].left==0){
        processInfoArray[idx].time = cur_time + t;
        processInfoArray[idx].currentBurstIndex++;
        processInfoArray[idx].type = 3;
        if(flag) printf("%-9d : Process %d is scheduled to run for time %d\n", cur_time, idx+1,t);
    }
    else{
        processInfoArray[idx].time = cur_time + q;
        processInfoArray[idx].type = 1;
        if(flag) printf("%-9d : Process %d is scheduled to run for time %d\n", cur_time, idx+1,q);
    }
    insert(eventQueue, idx, processInfoArray);
}

void Scheduler(int q){
    printf("%-9d : Starting\n",0);
    is_CPU_free = 1;
    ProcessInfo processInfoArray[MAX_PROCESSES];
    const char *fileName = "proc.txt";

    int n = readProcessInfo(fileName, processInfoArray);
    if (n == -1) {
        return ;
    }

    int tot_wait = 0;
    int tot_idle = 0;
    int pv_time = -1;
    bool e = 0;
    int st_time = 0;
    int ed_time = 0;

    MinHeap eventQueue;
    Queue readyQueue;
    initHeap(&eventQueue);
    init(&readyQueue, MAX_QUEUE_SIZE);
    int i;
    for(i=0;i<n;i++){
        insert(&eventQueue, i, processInfoArray);
    }
    while(!isEmpty(&eventQueue)){
        int idx = extractMin(&eventQueue, processInfoArray);
        int time = processInfoArray[idx].time;
        if(!e){
            st_time = time;
            e = 1;
        }
        if(processInfoArray[idx].type==0){                       // Arrival Event
            if(flag) printf("%-9d : Process %d joins ready queue upon arrival\n", time, idx+1);
            enqueue(&readyQueue, idx);
        }
        else if (processInfoArray[idx].type==1){                // CPU Timeout Event
            if(flag) printf("%-9d : Process %d joins ready queue after timeout\n", time, idx+1);
            enqueue(&readyQueue, idx);
            is_CPU_free = 1;
        }
        else if (processInfoArray[idx].type==2){                // IO Completion Event
            if(flag) printf("%-9d : Process %d joins ready queue after IO completion\n", time, idx+1);
            enqueue(&readyQueue, idx);
        }
        else{                                                   // CPU Burst End Event
            if(processInfoArray[idx].currentBurstIndex == processInfoArray[idx].burstCount){
                int turn = time - processInfoArray[idx].arrivalTime;
                double per = (turn*1.0)/processInfoArray[idx].tot;
                per *= 100;
                per += 0.5;
                tot_wait += turn-processInfoArray[idx].tot;
                printf("%-9d : Process %6d exits. Turnaround time = %d (%d%%), Wait time = %d\n", time, idx+1, turn, (int)per, turn-processInfoArray[idx].tot);
            }
            else{
                processInfoArray[idx].time += processInfoArray[idx].bursts[processInfoArray[idx].currentBurstIndex].duration;
                processInfoArray[idx].currentBurstIndex++;
                processInfoArray[idx].left = processInfoArray[idx].bursts[processInfoArray[idx].currentBurstIndex].duration;
                processInfoArray[idx].type = 2;
                insert(&eventQueue, idx, processInfoArray);
            }
            is_CPU_free = 1;
        }
        if(is_CPU_free){
            if(!isempty(&readyQueue)){
                if(pv_time != -1){
                    tot_idle += time - pv_time;
                    pv_time = -1;
                }
                reschedule(&readyQueue, processInfoArray, &eventQueue, q, time);
            }
            else{
                if(flag) printf("%-9d : CPU goes idle\n", time);
                if(pv_time==-1) pv_time = time;
            }
        }
        ed_time = time;
    }
    double w = (tot_wait*1.0)/n;
    int tot = ed_time-st_time;
    printf("\n");
    printf("Average wait time = %.2lf\n", w);
    printf("Total turnaround time = %d\n", tot);
    printf("CPU idle time = %d\n", tot_idle);
    double CPU_util = (tot-tot_idle)*1.0/tot;
    CPU_util *= 100;
    printf("CPU utilization = %.2lf%%\n", CPU_util);
    printf("\n");
}

int main() {
    q = 1000000000;
    initialize_flag();
    printf("**** FCFS Scheduling ****\n");
    Scheduler(q);
    printf("\n");

    q = 10;
    initialize_flag();
    printf("**** RR Scheduling with q = 10 ****\n");
    Scheduler(q);
    printf("\n");

    q = 5;
    initialize_flag();
    printf("**** RR Scheduling with q = 5 ****\n");
    Scheduler(q);
    return 0;
}
