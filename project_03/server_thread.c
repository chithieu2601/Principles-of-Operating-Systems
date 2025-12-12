//Author: Chi Thieu
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <signal.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <pthread.h>

typedef struct {
    int connfd;
    pthread_mutex_t *log_mutex;
} ThreadArgs;

// Function to handle each client request
void *handle_client(void *arg) {
    ThreadArgs *targs = (ThreadArgs *)arg;
    int connfd = targs->connfd;
    pthread_mutex_t *log_mutex = targs->log_mutex;
    // Free the memory allocated in main()
    free(targs);

    struct timespec startTime, endTime;
    double diff;
    int fileLength = 0;

    char buffer[1024];
    char filename[1024];
    FILE *f;

    // Start timing for stats
    clock_gettime(CLOCK_REALTIME, &startTime);

    memset(buffer, 0, sizeof(buffer));
    memset(filename, 0, sizeof(filename));

    // Receive the HTTP request from the client
    int amt = recv(connfd, buffer, sizeof(buffer), 0);
    if (amt <= 0) {
        close(connfd);
        pthread_exit(NULL);
    }

    fprintf(stderr, "%s\n", buffer);

    // Parse the GET request to extract the filename
    if (sscanf(buffer, "GET /%s", filename) < 1) {
        strcpy(buffer, "HTTP/1.1 400 Bad Request\n\n");
        send(connfd, buffer, strlen(buffer), 0);
        close(connfd);
        pthread_exit(NULL);
    }

    // Try to open the requested file
    f = fopen(filename, "rb");
    if (!f) {
        // File not found
        strcpy(buffer, "HTTP/1.1 404 Not Found\n\n");
        send(connfd, buffer, strlen(buffer), 0);
    } else {
        // Send HTTP 200 response header
        char response[1024];
        struct stat file_stats;
        fstat(fileno(f), &file_stats);
        fileLength = file_stats.st_size;

        strcpy(response, "HTTP/1.1 200 OK\n");
        send(connfd, response, strlen(response), 0);

        time_t now = time(NULL);
        sprintf(response, "Date: %s", asctime(gmtime(&now)));
        send(connfd, response, strlen(response), 0);

        sprintf(response, "Content-Length: %d\n", fileLength);
        send(connfd, response, strlen(response), 0);

        strcpy(response, "Connection: close\n");
        send(connfd, response, strlen(response), 0);

        strcpy(response, "Content-Type: text/html\n\n");
        send(connfd, response, strlen(response), 0);

        // Send file content in chunks
        int bytes_read;
        do {
            bytes_read = fread(response, 1, sizeof(response), f);
            if (bytes_read > 0) {
                int sent = 0;
                while (sent < bytes_read) {
                    int chunk = send(connfd, response + sent, bytes_read - sent, 0);
                    // client closed or error
                    if (chunk <= 0) break;
                    sent += chunk;
                }
            }
        } while (bytes_read > 0);

        fclose(f);
    }

    // Measure end time and compute total request time
    clock_gettime(CLOCK_REALTIME, &endTime);
    diff = (endTime.tv_sec - startTime.tv_sec) +
           (endTime.tv_nsec - startTime.tv_nsec) / 1e9;

    pthread_mutex_lock(log_mutex);
    FILE *log = fopen("stats_thread.txt", "a");
    if (log) {
        fprintf(log, "%s\t%d\t%.4f\t%.4f\n\n",
                filename, fileLength,
                endTime.tv_sec + endTime.tv_nsec / 1e9, diff);
        fclose(log);
    }
    pthread_mutex_unlock(log_mutex);

    close(connfd);
    pthread_exit(NULL);
}

int main() {
    int sfd, connfd;
    struct sockaddr_in addr;
    pthread_mutex_t log_mutex;

    // Initialize mutex for logging
    pthread_mutex_init(&log_mutex, NULL);

    sfd = socket(PF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // Configure socket address
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // Bind the socket to the address
    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    //And set it up as a listening socket with a backlog of 10 pending connections
    if (listen(sfd, 10) < 0) {
        perror("listen failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Threaded server running on port 8080...\n");

    // Accept and handle clients indefinitely
    for (;;) {
        connfd = accept(sfd, NULL, NULL);
        if (connfd < 0) {
            perror("accept failed");
            continue;
        }

        // Create thread arguments
        pthread_t tid;
        ThreadArgs *targs = malloc(sizeof(ThreadArgs));
        targs->connfd = connfd;
        targs->log_mutex = &log_mutex;
        // Spawn a new thread for each client
        pthread_create(&tid, NULL, handle_client, targs);
        pthread_detach(tid);  // no join needed
    }

    close(sfd);
    pthread_mutex_destroy(&log_mutex);
    return 0;
}
