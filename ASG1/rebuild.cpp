#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include<bits/stdc++.h>
using namespace std;

#define sz(a) (int)a.size()
const int N = 300;  // parameter for buffer and vis size

int main(int argc, char *argv[]){
    FILE *file = fopen("foodep.txt","r");
    if(file==NULL){
        printf("No File named foodep.txt\n");
        return 0;
    }
    char buffer[N];
    int n = atoi(fgets(buffer, sizeof(buffer), file));
    int i,u = atoi(argv[1]);
    if(u==0) exit(0);
    if(argc==2){
        FILE *fp = (FILE *)fopen("done.txt", "w");
        for(i=0;i<n;i++){
            fprintf(fp, "%d", 0);
        }
        fclose(fp);
    }
    while(fgets(buffer, sizeof(buffer), file)){
        char num[10];
        sscanf(buffer, "%s", num);
        int ver = atoi(num);
        if(ver==u) break;
    }
    vector<char*> ch;
    char *ptr = buffer;
    while(1){
        if(*ptr==':'){
            ptr++;
            break;
        }
        ptr++;
    }
    if(*ptr==' ') ptr++;
    while(1){
        if(ptr >= buffer+strlen(buffer)-1 || *ptr==13 || *ptr=='\n') break;
        char num[10];
        sscanf(ptr,"%s", num);
        ptr += strlen(num)+1;
        ch.push_back(strdup(num));
    }
    FILE *fp = (FILE *)fopen("done.txt", "r");
    char vis[N];
    fgets(vis, sizeof(vis), fp);
    fclose(fp);
    for(i=0;i<sz(ch);i++){
        int id = fork();
        if(id){
            int status;
            waitpid(id, &status, 0);
        }
        else{
            if(*(vis+atoi(ch[i])-1)=='1') continue;
            execlp("./rebuild", "./rebuild", ch[i], "jhv", NULL);
            fp = (FILE *)fopen("done.txt", "r");
            fgets(vis, sizeof(vis), fp);
            fclose(fp);
        }
    }
    fp = (FILE *)fopen("done.txt", "r");
    fgets(vis, sizeof(vis), fp);
    for(i=0;i<sz(ch);i++){
        vis[atoi(ch[i])-1] = '1';
    }
    fclose(fp);
    if(sz(ch)==0){
        if(vis[u-1] != '1'){
            cout<<"foo"<<u<<" rebuilt\n";
            vis[u-1] = '1';
        }
    }
    else{
        if(vis[u-1] != '1'){
            cout<<"foo"<<u<<" rebuilt from ";
            for(int i=0;i<sz(ch);i++){
                if(ch[i]==0)continue;
                cout<<"foo"<<ch[i]<<" ";
            }
            cout<<"\n";
            vis[u-1] = '1';
        }
    }
    fp = (FILE *)fopen("done.txt", "w");
    for(i=0;i<n;i++){
        fprintf(fp, "%c", vis[i]);
    }
    fclose(fp);
    exit(0);
}