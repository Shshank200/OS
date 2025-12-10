#include<bits/stdc++.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
using namespace std;

int main(){
    int pipefd[2];
    pipe(pipefd);
    pid_t pid = fork();

    if (pid == 0) {  // Child
        char buf[100];
        printf("Child trying to read...\n");
        read(pipefd[0], buf, sizeof(buf));  // Will get stuck here!
        printf("Child read: %s\n", buf);
    }
    else {  // Parent
        write(pipefd[1], "hello", 5);
        // Didn't close write end
        sleep(5);  // Do other work
        printf("Parent done\n");
    }
}
