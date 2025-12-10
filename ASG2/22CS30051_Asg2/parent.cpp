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

vector<int> states;
int i,cnt;

void handle_usr2(int sig){
    states[i] = 0;
    cnt--;
    // print("FAIL in parent")
}

void handle_usr1(int sig){
    // print("CATCH in parent")
}

int main(int argc, char *argv[]){
    int n = atoi(argv[1]);
    states.assign(n,1);
    cnt = n;
    FILE *fp = (FILE*) fopen("childpid.txt","w");
    fprintf(fp, "%d\n", n);
    fclose(fp);
    vector<int> ids;
    for(i=0;i<n;i++){
        int id = fork();
        if(id==0){  // Child process
            sleep(2);
            execlp("./child", "./child", NULL);
            exit(0);
        }
        else{
            fp = (FILE*) fopen("childpid.txt","a");
            fprintf(fp, "%d\n", id);
            ids.push_back(id);
            fclose(fp);
        }
    }
    printf("Parent: %d child processes created\n", n);
    fflush(stdout);
    printf("Parent: Waiting for child processes to read child database\n");
    fflush(stdout);
    sleep(5);
    struct sigaction usr2 = {0};
    usr2.sa_handler = &handle_usr2;
    usr2.sa_flags = SA_RESTART;
    sigaction(SIGUSR2, &usr2, NULL);

    struct sigaction usr1 = {0};
    usr1.sa_handler = &handle_usr1;
    usr1.sa_flags = SA_RESTART;
    sigaction(SIGUSR1, &usr1, NULL);

    // Width of each entry (use space for padding)
    int width = 8;

    for (int i = 1; i <= n; i++) {
        cout << setw(width) << i;
        cout.flush();
    }
    cout << endl;

    int j;

    while(1){
        for(i=0;i<n;i++){
            if(!states[i]) continue;
            cout << "+";
            cout.flush();
            for(j=0;j<=width*n;j++){
                cout << "-";
                cout.flush();
            }
            cout << "+\n";
            cout.flush();
            kill(ids[i], SIGUSR2);
            pause();
            int iid = fork();
            if(iid==0){ // D
                execlp("./dummy", "./dummy", NULL);
            }
            else{
                fp = (FILE*) fopen("dummycpid.txt","w");
                fprintf(fp,"%d",iid);
                fclose(fp);
                cout << "|";
                cout.flush();
                kill(ids[0],SIGUSR1);
                int status;
                waitpid(iid,&status,0);
                cout << " |\n";
                cout.flush();
            }
            if(cnt==1) break;
        }
        if(cnt==1) break;
    }

    cout << "+";
    cout.flush();
    for(j=0;j<=width*n;j++){
        cout << "-";
        cout.flush();
    }
    cout << "+\n";
    cout.flush();

    for (int i = 1; i <= n; i++) {
        cout << setw(width) << i;
        cout.flush();
    }
    cout << endl;

    for(i=0;i<n;i++){
        kill(ids[i], SIGINT);
    }

    exit(0);
}