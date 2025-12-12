/*
Description: The program will then run through the memory references of the file and display the action taken for each 
address (hit, page fault – no eviction, page fault – evict clean, page fault – evict dirty). 
When simulating the trace is over, print out summary statistics in the following format:
Algorithm: %s
Number of frames: %d
Total memory accesses: %d
Total page faults: %d
Total writes to disk: %d

*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAGE_SIZE 8192 // 8KB
#define MAX_FRAMES 1000 // maximum number of frames 
#define MAX_ACCESSES 5000000 // maximum number of memory access

//Frame structure
typedef struct {
    int page;
    int dirty;
    int ref;
    int valid;
} Frame;

Frame frames[MAX_FRAMES];
int numFrames = 0;

//Statistics and trace storage
int totalAccesses = 0;
int totalFaults = 0;
int totalWrites = 0;

int pageAccesses[MAX_ACCESSES];
int isWrite[MAX_ACCESSES];
int accessCount = 0;

int clockHand = 0;

//Computes page number
int getPageNumber(unsigned int addr) {
    return addr / PAGE_SIZE;
}

//Find page in memory
int findPage(int page) {
    for (int i = 0; i < numFrames; i++) {
        if (frames[i].valid && frames[i].page == page)
            return i;
    }
    return -1;
}

//Randomly evicts a frame
int pickRandomFrame() {
    return rand() % numFrames;
}

//Clock replacement
int pickClockFrame() {
    while (1) {
        if (frames[clockHand].ref == 0) {
            int victim = clockHand;
            clockHand = (clockHand + 1) % numFrames;
            return victim;
        }
        frames[clockHand].ref = 0;
        clockHand = (clockHand + 1) % numFrames;
    }
}

//OPT replacement
int pickOPTFrame(int currentIndex) {
    //Evicts the page that will be used farthest in the future
    //If a page is never used again, evict it immediately
    int farthest = -1;
    int victim = -1;
    for (int f = 0; f < numFrames; f++) {
        int nextUse = -1;
        int p = frames[f].page;
        for (int i = currentIndex + 1; i < accessCount; i++) {
            if (pageAccesses[i] == p) {
                nextUse = i;
                break;
            }
        }
        if (nextUse == -1) {
            return f;
        }
        if (nextUse > farthest) {
            farthest = nextUse;
            victim = f;
        }
    }
    return victim;
}

//Load page into memory
void loadPage(int frameIndex, int page, int store) {
    if (frames[frameIndex].valid && frames[frameIndex].dirty)
        totalWrites++;
    frames[frameIndex].page = page;
    frames[frameIndex].dirty = store;
    frames[frameIndex].ref = 1;
    frames[frameIndex].valid = 1;
}

int main(int argc, char *argv[]) {
    if (argc < 5) {
        printf("Usage: vmsim -n <numframes> -a <opt|rand|clock> <tracefile>\n");
        return 1;
    }

    numFrames = 0;
    char *algorithm = NULL;
    char *filename = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0 && i+1 < argc) {
            numFrames = atoi(argv[i+1]);
            i++;
        } else if (strcmp(argv[i], "-a") == 0 && i+1 < argc) {
            algorithm = argv[i+1];
            i++;
        } else {
            filename = argv[i];
        }
    }

    if (numFrames <= 0 || algorithm == NULL || filename == NULL) {
        printf("Usage: vmsim -n <numframes> -a <opt|rand|clock> <tracefile>\n");
        return 1;
    }

    for (int i = 0; i < numFrames; i++) {
        frames[i].valid = 0;
        frames[i].dirty = 0;
        frames[i].ref = 0;
    }

    srand(1234);

    //Store all accesses in arrays for OPt
    FILE *f = fopen(filename, "r");
    if (!f) {
        printf("Error: cannot open %s\n", filename);
        return 1;
    }

    char line[256];
    accessCount = 0;
    while (fgets(line, sizeof(line), f)) {
        char type;
        unsigned int addr;
        if (sscanf(line, " %c %x", &type, &addr) != 2)
            continue;
        if (type != 'I' && type != 'L' && type != 'S' && type != 'M')
            continue;

        int page = getPageNumber(addr);

        if (type == 'M') {
            pageAccesses[accessCount] = page;
            isWrite[accessCount] = 0;
            accessCount++;
            pageAccesses[accessCount] = page;
            isWrite[accessCount] = 1;
            accessCount++;
        } else {
            pageAccesses[accessCount] = page;
            isWrite[accessCount] = (type == 'S') ? 1 : 0;
            accessCount++;
        }
    }
    fclose(f);

    totalAccesses = 0;
    totalFaults = 0;
    totalWrites = 0;

    for (int idx = 0; idx < accessCount; idx++) {
        int page = pageAccesses[idx];
        int store = isWrite[idx];
        totalAccesses++;

        int frameIndex = findPage(page);

        if (frameIndex != -1) {
            frames[frameIndex].ref = 1;
            if (store) frames[frameIndex].dirty = 1;
            continue;
        }

        totalFaults++;

        //check free frame
        int chosen = -1;
        for (int f = 0; f < numFrames; f++) {
            if (!frames[f].valid) {
                chosen = f;
                break;
            }
        }

        if (chosen == -1) {
            if (strcmp(algorithm, "rand") == 0)
                chosen = pickRandomFrame();
            else if (strcmp(algorithm, "clock") == 0)
                chosen = pickClockFrame();
            else if (strcmp(algorithm, "opt") == 0)
                chosen = pickOPTFrame(idx);
        }

        loadPage(chosen, page, store);
    }

    //print results
    printf("Algorithm: %s\n", algorithm);
    printf("Number of frames: %d\n", numFrames);
    printf("Total memory accesses: %d\n", totalAccesses);
    printf("Total page faults: %d\n", totalFaults);
    printf("Total writes to disk: %d\n", totalWrites);

    return 0;
}
