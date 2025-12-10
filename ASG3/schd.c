#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define MAX_QUEUE_SIZE 100
#define MAX_HEAP_SIZE 100
#define MAX_BURSTS 100
#define MAX_PROCESSES 100

#define print(x) printf("%s\n", x);

int q;       // Time Quantum
bool is_CPU_free;
int CPU_free_time;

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
    int left                  // Current CPU Burst left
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

// typedef struct Event {
//     int time;       // Time of the event
//     int processID;  // Process ID (index in the process-info table)
//     int type;       // Type of event (0: arrival, 1: CPU timeout, 2: IO completion)
// } Event;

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

// Heapify down (used in extractMin)
void heapifyDown(MinHeap *heap, int idx, ProcessInfo processInfoArray[]) {
    int smallest = idx;
    int left = 2 * idx + 1;
    int right = 2 * idx + 2;

    if (left < heap->size && 
        (processInfoArray[heap->data[left]].time < processInfoArray[heap->data[smallest]].time || 
         (processInfoArray[heap->data[left]].time == processInfoArray[heap->data[smallest]].time && processInfoArray[heap->data[left]].id < processInfoArray[heap->data[smallest]].id))) {
        smallest = left;
    }

    if (right < heap->size && 
        (processInfoArray[heap->data[right]].time < processInfoArray[heap->data[smallest]].time || 
         (processInfoArray[heap->data[right]].time == processInfoArray[heap->data[smallest]].time && processInfoArray[heap->data[right]].id < processInfoArray[heap->data[smallest]].id))) {
        smallest = right;
    }

    if (smallest != idx) {
        swap(&heap->data[idx], &heap->data[smallest]);
        heapifyDown(heap, smallest, processInfoArray);
    }
}

// Heapify up (used in insert)
void heapifyUp(MinHeap *heap, int idx, ProcessInfo processInfoArray []) {
    int parent = (idx - 1) / 2;
    if (idx > 0 && 
        (processInfoArray[heap->data[idx]].time < processInfoArray[heap->data[parent]].time || 
        (processInfoArray[heap->data[idx]].time == processInfoArray[heap->data[parent]].time && processInfoArray[heap->data[idx]].type==1 && processInfoArray[heap->data[parent]].type!=1) ||
        (processInfoArray[heap->data[idx]].time == processInfoArray[heap->data[parent]].time && processInfoArray[heap->data[idx]].id < processInfoArray[heap->data[parent]].id))) {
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
        int burstDuration;
        while (fscanf(file, "%d", &burstDuration) == 1) {
            if (burstDuration == -1) break; // End of bursts for this process

            Burst burst;
            burst.duration = burstDuration;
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

void reschedule(Queue *readyQueue, ProcessInfo processInfoArray[], MinHeap *eventQueue, int q){
    // print("Ready Queue")
    // print_queue(readyQueue);
    int idx = dequeue(readyQueue);
    // printf("idx = %d\n", idx);
    int t = min(q, processInfoArray[idx].left);
    processInfoArray[idx].left -= t;
    if(processInfoArray[idx].left==0){
        processInfoArray[idx].time = max(processInfoArray[idx].time, CPU_free_time);
        processInfoArray[idx].time += t;
        CPU_free_time = processInfoArray[idx].time;
        // print("CPU Burst End")
        processInfoArray[idx].currentBurstIndex++;
        if(processInfoArray[idx].currentBurstIndex == processInfoArray[idx].burstCount){
            printf("Process %d completed at time %d\n", idx+1, processInfoArray[idx].time);
            return;
        }
        processInfoArray[idx].time += processInfoArray[idx].bursts[processInfoArray[idx].currentBurstIndex].duration;
        processInfoArray[idx].currentBurstIndex++;
        processInfoArray[idx].left = processInfoArray[idx].bursts[processInfoArray[idx].currentBurstIndex].duration;
        processInfoArray[idx].type = 2;
        // printf("%d\n", processInfoArray[idx].time);
    }
    else{
        processInfoArray[idx].time = max(processInfoArray[idx].time, CPU_free_time);
        processInfoArray[idx].time += q;
        CPU_free_time = processInfoArray[idx].time;
        processInfoArray[idx].type = 1;
        // printf("CPU Time = %d\n", processInfoArray[idx].time);
    }
    insert(eventQueue, idx, processInfoArray);
}

void Scheduler(int q){
    ProcessInfo processInfoArray[MAX_PROCESSES];
    const char *fileName = "proc.txt";

    int n = readProcessInfo(fileName, processInfoArray);
    if (n == -1) {
        return ;
    }

    // printProcessInfo(processInfoArray, n);

    MinHeap eventQueue;
    Queue readyQueue;
    initHeap(&eventQueue);
    init(&readyQueue, MAX_QUEUE_SIZE);
    int currentTime = 0;
    int i;
    for(i=0;i<n;i++){
        insert(&eventQueue, i, processInfoArray);
    }
    while(eventQueue.size!=0){
        // print_heap(&eventQueue);
        int idx = extractMin(&eventQueue, processInfoArray);
        // printf("Current Time = %d\n" , processInfoArray[idx].time);
        // printf("CPU Free Time = %d\n" , CPU_free_time);
        // printf("Ready size = %d\n" , readyQueue.size);
        if(readyQueue.size != 0 && CPU_free_time <= processInfoArray[idx].time){
            reschedule(&readyQueue, processInfoArray, &eventQueue, q);
            insert(&eventQueue, idx, processInfoArray);
            continue;
            // printf("CPU Free Time = %d\n" , CPU_free_time);
        }
        // printf("final Current Time = %d\n" , processInfoArray[idx].time);
        // printf("final CPU Free Time = %d\n" , CPU_free_time);
        if(processInfoArray[idx].type==0){      // Arrival Event
            // printf("Arrival Event = %d\n", idx);
            enqueue(&readyQueue, idx);
        }
        else if (processInfoArray[idx].type==1){     // CPU Timeout Event
            // printf("CPU Timeout Event = %d\n", idx);
            enqueue(&readyQueue, idx);
        }
        else{      // IO Completion Event
            // printf("IO Completion Event = %d\n", idx);
            enqueue(&readyQueue, idx);
        }
        while(readyQueue.size != 0 && CPU_free_time <= processInfoArray[idx].time){
            reschedule(&readyQueue, processInfoArray, &eventQueue, q);
            // printf("CPU Free Time = %d\n" , CPU_free_time);
        }
        if(eventQueue.size==0 && readyQueue.size!=0){
            reschedule(&readyQueue, processInfoArray, &eventQueue, q);
        }
    }
    // printf("Event Queue size = %d\n", eventQueue.size);
    // printf("Ready Queue size = %d\n", readyQueue.size);
    // while(readyQueue.size != 0){
    //     reschedule(&readyQueue, processInfoArray, &eventQueue, q);
    // }
}

// Main Scheduling Logic
int main() {
    q = 5;
    is_CPU_free = 1;
    int CPU_free_time = 0;
    Scheduler(q);
    return 0;
}
