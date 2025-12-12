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

#define CACHE_SIZE 5
#define MAX_FILE_SIZE 10000

// Structure to represent one cached file
typedef struct {
    char name[256];
    char data[MAX_FILE_SIZE];
    int size;
} CacheEntry;

// Cache structure with entries and locks
typedef struct {
    CacheEntry entries[CACHE_SIZE];
    int count;
    pthread_mutex_t lock;
    pthread_mutex_t log_lock;
} Cache;

Cache cache;

// Search for filename in cache
int find_in_cache(const char *filename) {
    for (int i = 0; i < cache.count; i++) {
        if (strcmp(cache.entries[i].name, filename) == 0)
            return i;
    }
    return -1;
}

// Add a new file to cache
void add_to_cache(const char *filename, const char *data, int size) {
    if (cache.count < CACHE_SIZE) {
        strcpy(cache.entries[cache.count].name, filename);
        memcpy(cache.entries[cache.count].data, data, size);
        cache.entries[cache.count].size = size;
        cache.count++;
    } else {
        // Evict oldest
        for (int i = 1; i < CACHE_SIZE; i++)
            cache.entries[i - 1] = cache.entries[i];
        strcpy(cache.entries[CACHE_SIZE - 1].name, filename);
        memcpy(cache.entries[CACHE_SIZE - 1].data, data, size);
        cache.entries[CACHE_SIZE - 1].size = size;
    }
}
// Function to handle each client request
void *handle_client(void *arg) {
    int connfd = *(int *)arg;
    free(arg);

    struct timespec startTime, endTime;
    double diff;
    char buffer[1024];
    char filename[256];
    int fileLength = 0;

    // Start timer for request
    clock_gettime(CLOCK_REALTIME, &startTime);
    memset(buffer, 0, sizeof(buffer));
    memset(filename, 0, sizeof(filename));

    // Receive client request (simple HTTP GET)
    int amt = recv(connfd, buffer, sizeof(buffer), 0);
    if (amt <= 0) {
        close(connfd);
        pthread_exit(NULL);
    }

    // Parse "GET /filename"
    if (sscanf(buffer, "GET /%s", filename) < 1) {
        strcpy(buffer, "HTTP/1.1 400 Bad Request\n\n");
        send(connfd, buffer, strlen(buffer), 0);
        close(connfd);
        pthread_exit(NULL);
    }

    // Try to find the file in cache
    pthread_mutex_lock(&cache.lock);
    int idx = find_in_cache(filename);
    pthread_mutex_unlock(&cache.lock);

    char response[1024];
    char filedata[MAX_FILE_SIZE];
    int size = 0;
    int fromCache = 0;

    if (idx >= 0) {
        // found in cache
        fromCache = 1;
        memcpy(filedata, cache.entries[idx].data, cache.entries[idx].size);
        size = cache.entries[idx].size;
    } else {
        // couldn't found - read from disk
        FILE *f = fopen(filename, "rb");
        if (!f) {
            strcpy(buffer, "HTTP/1.1 404 Not Found\n\n");
            send(connfd, buffer, strlen(buffer), 0);
            close(connfd);
            pthread_exit(NULL);
        }
        size = fread(filedata, 1, sizeof(filedata), f);
        fclose(f);
        fileLength = size;

        // Add new file to cache
        pthread_mutex_lock(&cache.lock);
        add_to_cache(filename, filedata, size);
        pthread_mutex_unlock(&cache.lock);
    }

    // Send HTTP response headers
    strcpy(response, "HTTP/1.1 200 OK\n");
    send(connfd, response, strlen(response), 0);

    sprintf(response, "Content-Length: %d\n", size);
    send(connfd, response, strlen(response), 0);

    strcpy(response, "Connection: close\n");
    send(connfd, response, strlen(response), 0);

    strcpy(response, "Content-Type: text/html\n\n");
    send(connfd, response, strlen(response), 0);

    // Function to handle each client request
    send(connfd, filedata, size, 0);

    clock_gettime(CLOCK_REALTIME, &endTime);
    diff = (endTime.tv_sec - startTime.tv_sec) +
           (endTime.tv_nsec - startTime.tv_nsec) / 1e9;

    // Log request details
    pthread_mutex_lock(&cache.log_lock);
    FILE *log = fopen("stats_cached.txt", "a");
    if (log) {
        fprintf(log, "%s\t%d\t%.4f\t%.4f\n\n",
                filename, size,
                endTime.tv_sec + endTime.tv_nsec / 1e9, diff,
                fromCache ? "CACHED" : "DISK");
        fclose(log);
    }
    pthread_mutex_unlock(&cache.log_lock);

    close(connfd);
    pthread_exit(NULL);
}

int main() {
    int sfd, connfd;
    struct sockaddr_in addr;

    // Initialize cache and mutexes
    cache.count = 0;
    pthread_mutex_init(&cache.lock, NULL);
    pthread_mutex_init(&cache.log_lock, NULL);

    sfd = socket(PF_INET, SOCK_STREAM, 0);
    if (sfd < 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }

    // Allow address reuse to avoid bind errors
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    if (listen(sfd, 10) < 0) {
        perror("listen failed");
        close(sfd);
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "Cached server running on port 8080...\n");

    // Accept connections 
    for (;;) {
        connfd = accept(sfd, NULL, NULL);
        if (connfd < 0) {
            perror("accept failed");
            continue;
        }

        pthread_t tid;
        int *arg = malloc(sizeof(int));
        *arg = connfd;
        pthread_create(&tid, NULL, handle_client, arg);
        pthread_detach(tid);
    }

    close(sfd);
    pthread_mutex_destroy(&cache.lock);
    pthread_mutex_destroy(&cache.log_lock);
    return 0;
}
