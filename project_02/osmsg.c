#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

#define SYS_SEND 451
#define SYS_GET  452

// Wrapper for send syscall
int send_msg(char *to, char *msg, char *from) {
    return syscall(SYS_SEND, to, msg, from);
}

// Wrapper for get syscall
int get_msg(char *to, char *msg, char *from) {
    return syscall(SYS_GET, to, msg, from);
}

// Get current username
void get_username(char *buf, size_t size) {
    char *user = getenv("USER");
    if (user != NULL)
        strncpy(buf, user, size);
    else
        strncpy(buf, "unknown", size);
    buf[size - 1] = '\0';
}

int main(int argc, char *argv[]) {
    char username[256];
    char buffer[1024];
    char from[256];
    int ret;

    get_username(username, sizeof(username));

    // Send message: osmsg -s <user> "message"
    if (argc >= 4 && strcmp(argv[1], "-s") == 0) {
        ret = send_msg(argv[2], argv[3], username);
        if (ret != 0)
            fprintf(stderr, "Error: failed to send message (%d)\n", ret);
    }

    // Receive message: osmsg -r
    else if (argc >= 2 && strcmp(argv[1], "-r") == 0) {
        do {
            ret = get_msg(username, buffer, from);
            if (ret >= 0)
                printf("%s said: \"%s\"\n", from, buffer);
            else if (ret < -1)
                fprintf(stderr, "Error: failed to receive message (%d)\n", ret);
        } while (ret == 1);
    }

    // Invalid usage (optional — shows only an error)
    else {
        fprintf(stderr, "Error: invalid arguments.\n");
    }

    return 0;
}