#include<bits/stdc++.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include "boardgen.c"
using namespace std;

#define print(x) cout << x << '\n';
#define child 9

int fd[child][2];
int A[9][9], S[9][9];

void print_help(){
    int i,j;
    // Help message
    print("Commands Supported")
    print("\tn              Start new game")
    print("\tp b c d        Put digit d[1-9] at cell c[0-8] of block b[0-8]")
    print("\ts              Show solution")
    print("\th              Print this help message")
    print("\tq              Quit")
    print("\nNumbering Schemes for blocks and cells")
    string s = "    +---+---+---+";
    for(i=0;i<3;i++){
        print(s)
        cout << "    |";
        for(j=0;j<3;j++){
            printf("%2d |", i*3+j);
        }
        cout << endl;
    }
    print(s)
}

void start_new(bool w){
    int i,j;
    if(!w) newboard(A,S);
    int std_out = dup(1);
    for(i=0;i<9;i++){
        for(j=0;j<9;j++){
            int br = i/3;
            int bc = j/3;
            int bl = br*3+bc;
            char num[10];
            if(w) snprintf(num, sizeof(num), "%d", S[i][j]);
            else snprintf(num, sizeof(num), "%d", A[i][j]);
            int ret = dup2(fd[bl][1], 1);
            assert(ret==1);
            printf("%s\n", num);
            fflush(stdout);
        }
    }
    dup2(std_out, 1);
    // For Debugging
    
    // for(i=0;i<9;i++){
    //     for(j=0;j<9;j++){
    //         if(w) cout << S[i][j] << ' ';
    //         else cout << A[i][j] << ' ';
    //     }
    //     cout << endl;
    // }
}

int main(){
    int i,j;
    
    for(i=0;i<9;i++){
        pipe(fd[i]);
    }

    for(i=0;i<child;i++){
        int id = fork();
        if(id==0){
            int row = i/3;
            int col = i%3;
            char buf[100];
            snprintf(buf, sizeof(buf), "%d %d %d %d %d %d", fd[i][0], fd[i][1], fd[row*3 + (col+1)%3][1], fd[row*3 + (col+2)%3][1], fd[(i+3)%9][1], fd[(i+6)%9][1]);
            char bfdin[10], bfdout[10], rn1fdout[10], rn2fdout[10], cn1fdout[10], cn2fdout[10];
            sscanf(buf,"%s %s %s %s %s %s", bfdin, bfdout, rn1fdout, rn2fdout, cn1fdout, cn2fdout);
            char blockno[15], title[15];
            snprintf(blockno,sizeof(blockno) ,"%d", i);
            snprintf(title,sizeof(title) ,"Block %d", i);
            int x = 800 + (i % 3) * 300;
            int y = 100 + (i / 3) * 300;
            char geometry[20];
            snprintf(geometry, sizeof(geometry), "17x8+%d+%d", x, y);
            execlp("xterm", "xterm", "-T", title, "-fa", "Monospace" ,"-fs", "15" , "-fg", "White", "-geometry", geometry , "-bg", "#331100","-e", "./block", blockno, bfdin , bfdout, rn1fdout, rn2fdout, cn1fdout, cn2fdout, NULL);
            return 0;
        }
    }
    for(i=0;i<9;i++) close(fd[i][0]);

    print_help();

    while(1){
        char c;
        cin >> c;
        if(c=='q'){
            int std_out = dup(1);
            for(i=0;i<9;i++){
                dup2(fd[i][1], 1);
                printf("q\n");
                fflush(stdout);
            }
            dup2(std_out, 1);
            return 0;
        }
        else if(c=='n'){
            int std_out = dup(1);
            for(i=0;i<9;i++){
                dup2(fd[i][1], 1);
                printf("n\n");
                fflush(stdout);
            }
            dup2(std_out, 1);
            start_new(0);
        }
        else if(c=='h') print_help();
        else if(c=='s'){
            int std_out = dup(1);
            for(i=0;i<9;i++){
                dup2(fd[i][1], 1);
                printf("n\n");
                fflush(stdout);
            }
            dup2(std_out, 1);
            start_new(1);
        }
        else if(c=='p'){
            int b,c,d;
            cin >> b >> c >> d;
            if(!(0<=b && b<9 && 0<=c && c<9)) print("Invalid range")
            else{
                char msg[6];
                snprintf(msg, sizeof(msg), "%c %d %d", 'p', c, d);
                int std_out = dup(1);
                dup2(fd[b][1], 1);
                printf("%s\n", msg);
                fflush(stdout);
                dup2(std_out, 1);
            }
        }
        else print("Invalid Command")
    }
}