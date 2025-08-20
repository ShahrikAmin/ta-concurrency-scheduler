#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <string.h>

// Important declarations
#define NUM_TAS 5
#define NUM_ENTRIES 20
#define MAX_ROUNDS 3
#define SHARED_MEMORY_NAME "/grade_shared_mem"
#define SEMAPHORE_PREFIX "/ta_semaphore"

sem_t *ta_semaphores[NUM_TAS];

// Structure for shared memory
typedef struct {
    int entries[NUM_ENTRIES];
    int current_position[NUM_TAS];    // Individual index for each TA
    int finished_rounds[NUM_TAS]; 
} shared_memory_t;

// Simulate random delay
void simulate_delay(int lower_bound, int upper_bound) {
    int delay = lower_bound + rand() % (upper_bound - lower_bound + 1);
    sleep(delay);
}

// Function for TA process
void ta_function(int ta_id, shared_memory_t *shared_mem) {
    char log_filename[20];
    snprintf(log_filename, sizeof(log_filename), "TA_%d_log.txt", ta_id + 1);

    FILE *log_file = fopen(log_filename, "w");

    while (shared_mem->finished_rounds[ta_id] < MAX_ROUNDS) {
        // Wait for TA's semaphore
        sem_wait(ta_semaphores[ta_id]);

        // Get TA's current index
        int current_idx = shared_mem->current_position[ta_id];
        int entry_id = shared_mem->entries[current_idx];
        int score = rand() % 11; // Random score between 0 and 10

        if (entry_id == 9999) {
            simulate_delay(1, 5);  // Delay for access
            printf("TA %d: Accessed entry %d from the shared memory.\n", ta_id + 1, entry_id);

            // Simulate grading
            simulate_delay(1, 10);  // Delay for marking
            printf("TA %d: Marked entry %04d with score %d.\n", ta_id + 1, entry_id, score);
            fprintf(log_file, "Entry %04d: Score %d\n", entry_id, score);

            shared_mem->current_position[ta_id] = 0;
            shared_mem->finished_rounds[ta_id]++;
            printf("TA %d: Finished round %d.\n", ta_id + 1, shared_mem->finished_rounds[ta_id]);
            sem_post(ta_semaphores[ta_id]);  // Release semaphore and continue
            continue;
        }

        // Move to next entry
        shared_mem->current_position[ta_id] = (current_idx + 1) % (NUM_ENTRIES + 1);

        simulate_delay(1, 5);  // Delay for access
        printf("TA %d: Accessed entry %d from the shared memory.\n", ta_id + 1, entry_id);

        // Simulate grading
        simulate_delay(1, 10);  // Delay for marking
        printf("TA %d: Marked entry %04d with score %d.\n", ta_id + 1, entry_id, score);
        fprintf(log_file, "Entry %04d: Score %d\n", entry_id, score);

        // Release the semaphore
        sem_post(ta_semaphores[ta_id]);
    }

    fclose(log_file);
    printf("TA %d has completed grading for all entries in %d rounds.\n", ta_id + 1, MAX_ROUNDS);
}

int main() {

    srand(time(NULL));  // Seed the random number generator

    // Initialize shared memory
    int shared_mem_fd = shm_open(SHARED_MEMORY_NAME, O_CREAT | O_RDWR, 0666);

    ftruncate(shared_mem_fd, sizeof(shared_memory_t));  // Set shared memory size
    shared_memory_t *shared_mem = mmap(0, sizeof(shared_memory_t), PROT_READ | PROT_WRITE, MAP_SHARED, shared_mem_fd, 0);

    // Open database file
    FILE *db_file = fopen("database.txt", "r");

    for (int i = 0; i < NUM_ENTRIES; i++) {
        if (fscanf(db_file, "%d", &shared_mem->entries[i]) != 1) {  // Error checking
            perror("Error reading database.txt");
            fclose(db_file);
            exit(1);
        }
    }
    fclose(db_file);

    // Initialize TA indices and completed rounds
    for (int i = 0; i < NUM_TAS; i++) {
        shared_mem->current_position[i] = 0;
        shared_mem->finished_rounds[i] = 0;
    }

    // Initialize semaphores
    for (int i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        snprintf(sem_name, sizeof(sem_name), "%s%d", SEMAPHORE_PREFIX, i + 1);
        ta_semaphores[i] = sem_open(sem_name, O_CREAT, 0644, 1);
    }

    // Fork processes for each TA
    for (int i = 0; i < NUM_TAS; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            ta_function(i, shared_mem);
            exit(0);
        }
    }

    // Wait for all TA processes to complete
    for (int i = 0; i < NUM_TAS; i++) {
        wait(NULL);
    }

    // Clean up shared memory and semaphores
    munmap(shared_mem, sizeof(shared_memory_t));
    shm_unlink(SHARED_MEMORY_NAME);
    for (int i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        snprintf(sem_name, sizeof(sem_name), "%s%d", SEMAPHORE_PREFIX, i + 1);
        sem_close(ta_semaphores[i]);
        sem_unlink(sem_name);
    }

    printf("All TAs have completed grading.\n");
    return 0;
}
