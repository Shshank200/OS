/***********************************************************************
* Shshank Mittal
* 22CS30051
***********************************************************************/
#include <iostream>
#include <fstream>
#include <queue>
#include <cstring>
#include <cstdlib>

using namespace std;

/* Constants */
#define PAGE_SIZE         4096         // bytes
#define INT_SIZE          4            // bytes
#define INT_PER_PAGE      (PAGE_SIZE/INT_SIZE)  // 1024 integers per page

#define OS_MEMORY_MB      16
#define TOTAL_MEMORY_MB   64
#define USER_MEMORY_MB    (TOTAL_MEMORY_MB - OS_MEMORY_MB)
// Total user frames: 48MB / 4KB = 12288 frames
#define TOTAL_USER_FRAMES (USER_MEMORY_MB * 1024 * 1024 / PAGE_SIZE)

#define PT_ENTRIES        2048         // page table size per process
#define ESSENTIAL_PAGES   10           // pages used for essential segments

// In our 16-bit page-table entry, the MSB (bit 15) is the valid bit.
#define VALID_MASK        0x8000       // 1000 0000 0000 0000 in hex
#define FRAME_MASK        0x7FFF       // lower 15 bits for frame number

/* Process structure */
struct Process {
    int id;             // process id
    int s;              // size of array A (number of integers)
    int current_search; // index of current search to perform
    unsigned short pt[PT_ENTRIES];  // page table (16-bit entries)
    int* search_keys;   // dynamic array of m search indices
    int swapped;        // 0: active, 1: swapped out, 2: terminated
    int L;
    int R;

    Process() : id(0), s(0), current_search(0), search_keys(nullptr), swapped(0), L(0), R(0) {
        memset(pt, 0, sizeof(pt));
    }
};

int n, m;  // number of processes and searches per process
Process* proc_arr = nullptr;  // array of processes

// Queue of free frame numbers.
queue<int> freeFrameQueue;

long total_page_accesses = 0;
long total_page_faults = 0;
long total_swaps = 0;
int min_active = 1000000;  // degree of multiprogramming (min active processes)

/* Count allocated frames in a process's page table.
   We simply count the number of valid entries (i.e., those with MSB set). */
int count_allocated_frames(Process* p) {
    int count = 0;
    for (int i = 0; i < PT_ENTRIES; i++) {
        if (p->pt[i] & VALID_MASK)
            count++;
    }
    return count;
}

/* Free all frames allocated to a process (simulate swap-out or termination).
   Clears the valid bit in all page table entries and returns number of frames freed.
   Also, returns the freed frame numbers to the free-frame queue.
*/
int free_process_frames(Process* p) {
    int freed = 0;
    for (int i = 0; i < PT_ENTRIES; i++) {
        if (p->pt[i] & VALID_MASK) {
            int frame_num = p->pt[i] & FRAME_MASK;
            freeFrameQueue.push(frame_num);
            p->pt[i] = 0;  // mark as invalid
            freed++;
        }
    }
    return freed;
}

/* Allocates a free frame number from the free-frame queue.
   Returns true and assigns the frame number in 'frame' if available; false otherwise.
*/
bool allocate_frame(int &frame) {
    if (freeFrameQueue.empty())
        return false;
    frame = freeFrameQueue.front();
    freeFrameQueue.pop();
    return true;
}

/* Swap in a process: allocate essential pages (pages 0-9) from free frames.
   Returns true on success, false if not enough free frames.
*/
bool swap_in(Process* p) {
    for (int i = 0; i < ESSENTIAL_PAGES; i++) {
        int frame;
        if (!allocate_frame(frame)) return false;  // Should not happen here.
        // Store the frame number along with the valid bit.
        p->pt[i] = VALID_MASK | (frame & FRAME_MASK);
    }
    p->swapped = 0;  // mark as active
    return true;
}

// For debugging: print the contents of a queue.
void print_queue(queue<int> q){
    cout << "Queue: ";
    while(!q.empty()){
        cout << q.front() << " ";
        q.pop();
    }
    cout << endl;

}

int main() {
    // Initialize the free frame list with all available frame numbers.
    // User frames are numbered from 0 to TOTAL_USER_FRAMES-1.
    for (int i = 0; i < TOTAL_USER_FRAMES; i++) {
        freeFrameQueue.push(i);
    }
    
    FILE* fp = fopen("search.txt", "r");
    if (fp == NULL) {
        perror("fopen search.txt");
        exit(1);
    }
    
    // Read n and m
    if (fscanf(fp, "%d %d", &n, &m) != 2) {
        cerr << "Error reading n and m" << endl;
        exit(1);
    }
    
    // Allocate process array
    proc_arr = new Process[n];
    
    // Each process, when loaded, gets its essential pages from the free-frame queue.
    for (int i = 0; i < n; i++) {
        proc_arr[i].id = i;
        proc_arr[i].current_search = 0;
        proc_arr[i].swapped = 0;
        int s;
        if (fscanf(fp, "%d", &s) != 1) {
            cerr << "Error reading size for process " << i << endl;
            exit(1);
        }
        proc_arr[i].s = s;
        proc_arr[i].L = 0;
        proc_arr[i].R = s - 1;
        proc_arr[i].search_keys = new int[m];
        for (int j = 0; j < m; j++) {
            int key;
            if (fscanf(fp, "%d", &key) != 1) {
                cerr << "Error reading search key for process " << i << ", search " << j << endl;
                exit(1);
            }
            proc_arr[i].search_keys[j] = key;
        }
        // Initialize page table to all zeros and load essential pages (pages 0 to 9)
        for (int j = 0; j < ESSENTIAL_PAGES; j++) {
            int frame;
            if (!allocate_frame(frame)) {
                cerr << "Not enough free frames for essential pages during initialization" << endl;
                exit(1);
            }
            proc_arr[i].pt[j] = VALID_MASK | (frame & FRAME_MASK);
        }
    }
    fclose(fp);
    
    // Use standard library queues for ready and swapped-out processes.
    queue<int> readyQ;
    queue<int> swapQ;
    for (int i = 0; i < n; i++) {
        readyQ.push(i);
    }
    
    cout << "+++ Simulation data read from file" << endl;
    cout << "+++ Kernel data initialized" << endl;

    Process* q = NULL;
    int terminated = 0;

    // Main simulation loop (round-robin scheduling)
    while (terminated < n) {
        int pid;
        Process* p;
        if(q != NULL){
            p = q;
            pid = p->id;
            q = NULL;
        }
        else{
            pid = readyQ.front();
            readyQ.pop();
            p = &proc_arr[pid];
        }
              
#ifdef VERBOSE
        cout << "   Search " <<  p->current_search+1 << " by Process " << p->id << endl;
#endif

        // Restart search bounds for the binary search
        int L = 0;
        int R = p->s - 1;
        int key = p->search_keys[p->current_search];
        bool swapped_out_here = false;
        
        while (L < R) {
            int M = (L + R) / 2;
            // Determine which page of array A is accessed.
            // Array A is stored starting from page number ESSENTIAL_PAGES.
            // Each page holds INT_PER_PAGE integers.
            int page_index = ESSENTIAL_PAGES + (M / INT_PER_PAGE);
            // Check if the page is loaded.
            if (p->pt[page_index] & VALID_MASK) {
                total_page_accesses++;
                if (key <= M)
                    R = M;
                else
                    L = M + 1;
            } else {
                // Page fault occurs.
                total_page_faults++;
                if (!freeFrameQueue.empty()) {
                    int frame;
                    if (!allocate_frame(frame)) {
                        cerr << "Unexpected error: unable to allocate frame" << endl;
                        exit(1);
                    }
                    p->pt[page_index] = VALID_MASK | (frame & FRAME_MASK);
                    // After loading, simulate the access again in next iteration. Thats why I have not updated total_page_accesses here.
                } else {
                    // No free frames available: swap out this process.
                    total_swaps++;
                    total_page_accesses++;
                    int active = (int)readyQ.size();
                    if ((unsigned)active < (unsigned)min_active)
                        min_active = active;
                    printf("+++ Swapping out process  %3d [%d active processes]\n", p->id, active);
                    
                    free_process_frames(p);
                    p->swapped = 1;
                    swapped_out_here = true;
                    break;  // abort current search; will be restarted after swap-in.
                }
            }
        } // end binary search loop

        cout << "size = " << (int)freeFrameQueue.size() << endl;
        
        if (swapped_out_here) {
            // Add process to swapped-out queue; its current search will be restarted upon swap-in.
            swapQ.push(pid);
        } else {
            // Binary search completed successfully.
            p->current_search++;
            // If process has completed all searches, it terminates.
            if (p->current_search == m) {
                p->swapped = 2;  // terminated.
                terminated++;
                // cout << "process = " << p->id << " Terminated = " << terminated << endl;
                // print_queue(readyQ);
                // print_queue(swapQ);
                free_process_frames(p);
                // After termination, if there is any swapped-out process waiting, swap one in.
                if (!swapQ.empty()) {
                    int qid = swapQ.front();
                    swapQ.pop();
                    q = &proc_arr[qid];
                    if (swap_in(q)) {
                        // readyQ.push(qid);
                        printf("+++ Swapping in process  %4d [%d active processes]\n", q->id, (int)readyQ.size()+1);
                    } else {
                        cerr << "Error: not enough free frames to swap in process " << q->id << endl;
                        exit(1);
                    }
                }
            } else {
                // Process still has searches left; re-enqueue it.
                readyQ.push(pid);
            }
        }
    } // end simulation loop
    
    // Final output.
    cout << "+++ Page access summary" << endl;
    cout << "   Total number of page accesses  =  " << total_page_accesses << endl;
    cout << "   Total number of page faults    =  " << total_page_faults << endl;
    cout << "   Total number of swaps          =  " << total_swaps << endl;
    cout << "   Degree of multiprogramming     =  " << (min_active == 1000000 ? n : min_active) << endl;
    
    // Free allocated memory.
    for (int i = 0; i < n; i++) {
        delete [] proc_arr[i].search_keys;
    }
    delete [] proc_arr;
    
    return 0;
}