#include<bits/stdc++.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
using namespace std;

#define print(x) cout << x << '\n';

int A[3][3], B[3][3];
int rn1fdout, rn2fdout, cn1fdout, cn2fdout, bfdout, bfdin, blockno;

void print_block() {
    // Clear screen and move cursor to top-left
    cout << "\033[2J\033[H";
    
    string s = "  +---+---+---+";
    for (int i = 0; i < 3; i++) {
        cout << s << "\n";
        cout << "  |";
        for (int j = 0; j < 3; j++) {
            printf("%2d |", B[i][j]); // Right-align numbers in 2-character width
        }
        cout << "\n";
    }
    cout << s << "\n";
    
    // Move cursor to line 8 for messages
    cout << "\033[8;1H";
    fflush(stdout);
}

void read_new() {
    char buf[10];
    for (int i = 0; i < 9; i++) {
        int x;
        char nl;
        scanf(" %d", &x);
        scanf("%c", &nl);
        // cin >> buf;
        int r = i / 3;
        int c = i % 3;
        A[r][c] = x;
        B[r][c] = A[r][c];
    }
    print_block();
}

void show_message(const char* msg) {
    cout << "\033[8;1H\033[2K"; // Clear 8th line and print message
    cout << msg;
    fflush(stdout);
}

int main(int argc, char* argv[]) {
    blockno = atoi(argv[1]);
    bfdin = atoi(argv[2]);
    bfdout = atoi(argv[3]);
    rn1fdout = atoi(argv[4]);
    rn2fdout = atoi(argv[5]);
    cn1fdout = atoi(argv[6]);
    cn2fdout = atoi(argv[7]);

    
    close(0);
    dup(bfdin);
    // close(bfdin);

    // Initialize B to 0
    memset(B, 0, sizeof(B));

    char title[10];
    snprintf(title, sizeof(title), "Block %d", blockno);
    print(title << " ready");

    char *buf;
    char cmnd;
    while (1) {
        scanf(" %c", &cmnd);
        if(cmnd == '\0' || cmnd == ' ') continue;

        if (cmnd == 'n') {
            read_new();
        } else if (cmnd == 'q') {
            show_message("Bye...");
            sleep(4);
            exit(0);
        } else if (cmnd == 'p') {
            int c, d;
            scanf(" %d %d", &c, &d);
            int row = c / 3;
            int col = c % 3;
            if (A[row][col] != 0) {
                show_message("Read-only cell");
                continue;
            }

            // Check block conflict
            bool conflict = false;
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    if (B[i][j] == d) {
                        conflict = true;
                        break;
                    }
                }
                if (conflict) break;
            }
            if (conflict) {
                show_message("Block conflict");
                continue;
            }

            // Check row conflicts in neighbors
            char row_msg[15];
            snprintf(row_msg, sizeof(row_msg), "%c %d %d %d", 'r', row, d, bfdout);
            int std_out = dup(1);
            int ret = dup2(rn1fdout, 1);
            assert(ret == 1);
            printf("%s\n", row_msg);
            fflush(stdout);
            
            
            char row_resp1;
            scanf(" %c", &row_resp1);
            while(row_resp1 == ' ' || row_resp1 == '\0') scanf(" %c", &row_resp1);

            dup2(rn2fdout, 1);
            printf("%s\n", row_msg);
            fflush(stdout);

            char row_resp2;
            scanf(" %c", &row_resp2);

            dup2(std_out, 1);

            while(row_resp2 == ' ' || row_resp2 == '\0') scanf(" %c", &row_resp2);
            
            if (row_resp1 == '0' || row_resp2 == '0') {
                show_message("Row conflict");
                continue;
            }

            // Check column conflicts in neighbors
            char col_msg[15];
            snprintf(col_msg, sizeof(col_msg), "%c %d %d %d", 'c', col, d, bfdout);
            ret = dup2(cn1fdout, 1);
            assert(ret == 1);
            printf("%s\n", col_msg);
            fflush(stdout);
            
            char col_resp1;
            scanf(" %c", &col_resp1);
            while(col_resp1 == ' ' || col_resp1 == '\0') scanf(" %c", &col_resp1);
            
            dup2(cn2fdout, 1);
            printf("%s\n", col_msg);
            fflush(stdout);

            char col_resp2;
            scanf(" %c", &col_resp2);
            while(col_resp2 == ' ' || col_resp2 == '\0') scanf(" %c", &col_resp2);

            dup2(std_out, 1);

            if (col_resp1 == '0' || col_resp2 == '0') {
                show_message("Column conflict");
                continue;
            }

            // Update grid
            B[row][col] = d;
            print_block();
        } else if (cmnd == 'r' || cmnd == 'c') {
            int row_or_col, d, fdout;
            scanf(" %d", &row_or_col);
            scanf(" %d", &d);
            scanf(" %d", &fdout);;
            char resp = '1';
            if (cmnd == 'r') {
                for (int j = 0; j < 3; j++) {
                    if (B[row_or_col][j] == d) {
                        resp = '0';
                        break;
                    }
                }
            } else { // 'c'
                for (int i = 0; i < 3; i++) {
                    if (B[i][row_or_col] == d) {
                        resp = '0';
                        break;
                    }
                }
            }

            int std_out = dup(1);
            int ret = dup2(fdout, 1);
            assert(ret==1);
            if((resp=='0')) printf("0\n");
            else printf("1\n");
            fflush(stdout);
            dup2(std_out, 1);
        } else {
            show_message("Invalid command");
        }
    }
    return 0;
}