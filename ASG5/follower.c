#include<stdio.h>
#include<stdlib.h>
#include<sys/ipc.h>
#include<sys/shm.h>
#include<sys/wait.h>
#include<unistd.h>
#include<sys/types.h>
#include<time.h>

int main(int argc, char* argv[]){
    int n = 1;
    if(argc != 1) n = atoi(argv[1]);
    
    int key = ftok("/", 'A');
    if(key == -1){
        perror("ftok");
        return 1;
    }

    int shmid = shmget(key, 0, 0666);
    if(shmid == -1){
        perror("shmget error\n");
        printf("Leader may be running\n");
        exit(0);
    }

    int* M = (int*)shmat(shmid, NULL, 0);
    if(M == (int*)-1){
        perror("shmat error\n");
        return 1;
    }

    for(int i=0;i<n;i++){
        int pid = fork();

        if(pid == -1){
            perror("fork error\n");
            return 1;
        }

        if(pid==0){
            if(M[0] == M[1]){
                printf("follower error: %d followers have already joined\n", M[0]);
                exit(1);
            }
            int num = ++M[1];
            printf("follower %d joins\n", num);

            srand(time(NULL) + num);
            while(1){
                if(M[2] == num || M[2] == -num){
                    if(M[2] == -num){
                        if(num == M[0]) M[2] = 0;
                        else M[2] = -(num + 1);

                        printf("follower %d leaves\n", num);
                        exit(0);
                    }

                    int x = rand() % 9 + 1;
                    M[num+3] = x;

                    if(M[2]==M[0]) M[2] = 0;
                    else M[2] = (num + 1);
                }
            }
        }
    }

    for(int i=0;i<n;i++){
        wait(NULL);
    }

    shmdt(M);
    return 0;
}