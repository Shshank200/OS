#include <bits/stdc++.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

using namespace std;
#define sz(x) ((int)(x).size())

// Structure to store UID to LOGIN mapping
struct User {
    int uid;
    string login;
};

// Global vector to hold users from /etc/passwd
vector<User> users;

void load_passwd(const string &passwd_file) {
    FILE* fp = fopen(passwd_file.c_str(), "r");
    if (!fp) {
        cerr << "Error opening " << passwd_file << ": " << strerror(errno) << endl;
        exit(EXIT_FAILURE);
    }

    char line[1024];
    while (fgets(line, sizeof(line), fp)) {
        // Remove trailing newline
        int len = strlen(line);
        if(len > 0 && line[len - 1] == '\n'){
            line[len - 1] = '\0';
        }

        // Each line: login:password:uid:gid:comment:home:shell
        char *login = strtok(line, ":");
        if (!login) continue;
        strtok(nullptr, ":"); // Skip password
        char *uid_str = strtok(nullptr, ":");
        if (!uid_str) continue;

        User user;
        user.uid = stoi(uid_str);
        user.login = login;
        users.push_back(user);
    }

    fclose(fp);
}


/* 
Returns the login id corresponding to a given uid using the users vector,
or returns "unknown" if not found.
*/
string get_login(int uid) {
    for (const auto &user : users) {
        if (user.uid == uid) {
            return user.login;
        }
    }
    return "unknown";
}

/* 
Returns true if the given filename ends with the extension (preceded by a dot),
otherwise returns false.
*/
bool has_extension(string &filename, string &ext) {
    if (sz(filename) < sz(ext) + 1) return false;
    int st = sz(filename) - sz(ext);
    if(filename[st-1] != '.') return false;
    for(int i = st; i < sz(filename); i++) {
        if (filename[i] != ext[i - st]) return false;
    }
    return true;
}

/*
Recursively searches the directory dname for regular files with the given extension.
It prints the serial number, owner, file size, and path for each matching file.
*/
void search_dir(string &dname, string &ext, int &file_count) {
    DIR *dir = opendir(dname.c_str());
    if (dir == nullptr) {
        cerr << "Cannot open directory '" << dname << "': " << strerror(errno) << endl;
        return;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        string name = entry->d_name;
        // Skip "." and ".." entries to avoid loops
        if (name == "." || name == "..")
            continue;

        // Build complete path for the entry
        string path = dname + "/" + name;

        struct stat statbuf;
        if (lstat(path.c_str(), &statbuf) < 0) {
            cerr << "lstat error on '" << path << "': " << strerror(errno) << endl;
            continue;
        }

        if (S_ISDIR(statbuf.st_mode)) {
            // Recursively search in subdirectories
            search_dir(path, ext, file_count);
        } else if (S_ISREG(statbuf.st_mode)) {
            if (has_extension(name, ext)) {
                ++file_count;
                string login = get_login(statbuf.st_uid);
                printf("%-8d: %-16s  %-16ld %s\n", file_count, login.c_str(), statbuf.st_size, path.c_str());
            }
        }
        // Other file types are ignored.
    }
    closedir(dir);
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        cerr << "Usage: " << argv[0] << " <directory> <extension>" << endl;
        return EXIT_FAILURE;
    }

    string dname = argv[1];
    string ext = argv[2];

    // Load /etc/passwd to build UID -> login mapping
    load_passwd("/etc/passwd");

    // Print header
    string no = "NO";
    string owner = "OWNER";
    string size = "SIZE";
    string name = "NAME";
    string dash_2 = "--";
    string dash_5 = "-----";
    string dash_4 = "----";
    printf("%-8s: %-16s %-16s %s\n", no.c_str(), owner.c_str(), size.c_str(), name.c_str());
    printf("%-8s  %-16s %-16s %s\n", dash_2.c_str(), dash_5.c_str(), dash_4.c_str(), dash_4.c_str());

    int file_count = 0;
    // Recursively search the directory
    search_dir(dname, ext, file_count);

    // Print summary
    cout << "+++ " << file_count << " files match the extension " << ext << endl;
    return EXIT_SUCCESS;
}
