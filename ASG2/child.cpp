#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include<bits/stdc++.h>
using namespace std;

#define p(v) for(int i=0;i<v.size();i++){cout << v[i] << ' ';}cout << endl;
#define s(s) for(auto it=s.begin();it!=s.end();it++){cout << *it << ' ';}cout << endl;
#define print(s) cout << s << endl;
#define all(a) (a).begin(), (a).end()
#define sz(a) (int)a.size()

int status;
int y = 0,n;
vector<int> ids;

void handle_usr2(int sig) {
    // Signal handler for SIGUSR2 (ball thrown to this child)
    int seed = time(0);
    seed += getpid();
    seed += y;
    y++;
    srand(seed);
    int t = rand() % 10;
    int catch_ball = t < 8; // 80% chance of catching the ball

    if (catch_ball) {
        status = 1;
        // printf("Child %d: CATCH\n", getpid());
        // fflush(stdout);
        kill(getppid(), SIGUSR1); // Notify parent that the ball was caught
    } else {
        status = 2;
        // printf("Child %d: MISS\n", getpid());
        // fflush(stdout);
        kill(getppid(), SIGUSR2); // Notify parent that the ball was missed
    }
}

void handle_usr1(int sig) {
    int id = getpid();
    int i;
    for(i=0;i<n;i++){
        if(ids[i]==id) break;
    }
    // Width of each entry (use space for padding)
    int width = 8;
    if(status==0){
        cout << setw(width) << "....";
        cout.flush();
    }
    else if(status==1){
        cout << setw(width) << "CATCH";
        cout.flush();
        status--;
    }
    else if(status==2){
        cout << setw(width) << "MISS";
        cout.flush();
        status++;
    }
    else if(status==3){
        cout << setw(width) << "";
        cout.flush();
    }
    if(i!=n-1) kill(ids[i+1],SIGUSR1);
    else{
        FILE *fp = (FILE*) fopen("dummycpid.txt","r");
        char buff[10];
        id = atoi(fgets(buff,sizeof(buff), fp));
        kill(id,SIGINT);
    }
}

void handle_sig_int(int sig){
    if(status==0){
        int i,id = getpid();
        for(i=0;i<n;i++){
            if(ids[i]==id) break;
        }
        printf("+++ Child %d: Yay! I am the winner!\n", i+1);
        fflush(stdout);
    }
    exit(0);
}

int main(int argc, char *argv[]){
    status = 0;
    FILE *fp = (FILE*) fopen("childpid.txt","r");
    char buffer[20]; 
    n = atoi(fgets(buffer, sizeof(buffer), fp));
    while(fgets(buffer, sizeof(buffer), fp)){
        ids.push_back(atoi(buffer));
    }
    fclose(fp);
    int id = getpid();
    struct sigaction usr2 = {0};
    usr2.sa_handler = &handle_usr2;
    usr2.sa_flags = SA_RESTART;
    sigaction(SIGUSR2, &usr2, NULL);

    struct sigaction usr1 = {0};
    usr1.sa_handler = &handle_usr1;
    usr1.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &usr1, NULL);

    struct sigaction sig_int = {0};
    sig_int.sa_handler = &handle_sig_int;
    sig_int.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sig_int, NULL);
    while(1){
        pause();
    }
}