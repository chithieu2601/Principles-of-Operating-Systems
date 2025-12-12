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
#include <sys/mman.h>

// Shared semaphore structure for synchronization
typedef struct {
    sem_t s;
} semaphore;

int main() {
    pid_t pid;
    int sfd, connfd;
    struct sockaddr_in addr;
    struct timespec startTime, endTime;
    double diff;
    int fileLength;

    // Shared semaphore allocation using mmap (shared memory)
    semaphore *sem = mmap(NULL, sizeof(semaphore),
                          PROT_READ | PROT_WRITE,
                          MAP_SHARED | MAP_ANONYMOUS,
                          -1, 0);
    if (sem == MAP_FAILED) {
        perror("mmap failed");
        exit(EXIT_FAILURE);
    }

    // Initialize semaphore (shared across processes)
    sem_init(&sem->s, 1, 1);

    // Create socket
    sfd = socket(PF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // Configure socket
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080); // Use 8080 instead of 80 (80 requires root)
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    // Bind socket
    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    // Listen for connections
    if (listen(sfd, 10) < 0) {
        perror("listen failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Server running on port 8080...\n");

    // Infinite accept loop
    for (;;) {
        connfd = accept(sfd, NULL, NULL);
        if (connfd < 0) {
            perror("accept failed");
            continue;
        }

        // Create child process for each connection
        pid = fork();
        if (pid == 0) {
            // Child process
            close(sfd);
            clock_gettime(CLOCK_REALTIME, &startTime);

            char buffer[1024];
            char filename[1024];
            FILE *f;

            memset(buffer, 0, sizeof(buffer));
            memset(filename, 0, sizeof(filename));

            int amt = recv(connfd, buffer, sizeof(buffer), 0);
            if (amt <= 0) {
                close(connfd);
                exit(0);
            }

            fprintf(stderr, "%s\n", buffer);

            // Extract filename from GET request (e.g., GET /file.txt)
            if (sscanf(buffer, "GET /%s", filename) < 1) {
                strcpy(buffer, "HTTP/1.1 400 Bad Request\n\n");
                send(connfd, buffer, strlen(buffer), 0);
                close(connfd);
                exit(0);
            }

            // If request was larger than buffer, discard remaining bytes
            if (amt == sizeof(buffer)) {
                while (recv(connfd, buffer, sizeof(buffer), 0) == sizeof(buffer));
            }

            // Try to open requested file
            f = fopen(filename, "rb");
            if (!f) {
                // If file not found, send 404 response
                strcpy(buffer, "HTTP/1.1 404 Not Found\n\n");
                send(connfd, buffer, strlen(buffer), 0);
            } else {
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
                // Send Connection and Content-Type headers
                int bytes_read;
                do {
                    bytes_read = fread(response, 1, sizeof(response), f);
                    if (bytes_read > 0) {
                        int sent = 0;
                        while (sent < bytes_read) {
                            int chunk = send(connfd, response + sent, bytes_read - sent, 0);
                            if (chunk <= 0) break;
                            sent += chunk;
                        }
                    }
                } while (bytes_read > 0);

                fclose(f);
            }

            clock_gettime(CLOCK_REALTIME, &endTime);
            diff = (endTime.tv_sec - startTime.tv_sec) +
                   (endTime.tv_nsec - startTime.tv_nsec) / 1e9;

            sem_wait(&sem->s);
            FILE *log = fopen("stats_proc.txt", "a");
            if (log) {
                fprintf(log, "%s\t%d\t%.4f\t%.4f\n\n",
                        filename, fileLength,
                        endTime.tv_sec + endTime.tv_nsec / 1e9, diff);
                fclose(log);
            }
            sem_post(&sem->s);

            close(connfd);
            exit(0);
        } else if (pid > 0) {
            // Parent process closes connection
            close(connfd);
        } else {
            perror("fork failed");
        }
    }

    sem_destroy(&sem->s);
    munmap(sem, sizeof(semaphore));
    close(sfd);
    return 0;
}
