#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        return 1;
    }

    if (pid == 0) {
        // Child process
        printf("Child process (PID: %d) is running and will exit.\n", getpid());
        exit(0); // Child process terminates
    } else {
        // Parent process
        printf("Parent process (PID: %d) is sleeping for 10 seconds.\n", getpid());
        sleep(2); // Simulate delay in parent handling the child
        printf("Parent process is now calling wait().\n");
        wait(NULL); // Reap the child process
    }

    return 0;
}
