#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

void *threadFunction(void *arg) {
    int *num = (int *)arg;
    printf("Thread number: %d\n", *num);
    return NULL;
}

int main() {
    pthread_t threads[5];
    int threadArgs[5];
    int i;

    for (i = 0; i < 5; i++) {
        threadArgs[i] = i + 1;
        if (pthread_create(&threads[i], NULL, threadFunction, &threadArgs[i]) != 0) {
            perror("Failed to create thread");
            return 1;
        }
    }

    for (i = 0; i < 5; i++) {
        if (pthread_join(threads[i], NULL) != 0) {
            perror("Failed to join thread");
            return 1;
        }
    }

    return 0;
}