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
#define STUDENTS_PER_ROUND 20
#define NUM_ROUNDS 3
#define SHARED_MEM_NAME "/student_shared_mem"
#define SEMAPHORE_BASE_NAME "/ta_sem"

// Semaphore names for each TA
sem_t *semaphores[NUM_TAS];
sem_t *shared_access_memory; 

typedef struct {
    int students[STUDENTS_PER_ROUND]; 
    int index_of_curr[NUM_TAS];      
} shared_data_t;


void random_delay(int min, int max) {
    int delayed_time = min + rand() % (max - min + 1);
    sleep(delayed_time);
}

// TA process function
void teaching_assisant(int id_of_ta, shared_data_t *shared_data) {
    int rounds = 0;

    while (rounds < NUM_ROUNDS) {
        // Lock semaphores
        sem_wait(semaphores[id_of_ta]);
        sem_wait(shared_access_memory);

        
        printf("TA %d accessing shared memory.\n", id_of_ta + 1);

        //next student
        int index = shared_data->index_of_curr[id_of_ta];
        int student_number = shared_data->students[index];

        // Update index
        shared_data->index_of_curr[id_of_ta] = (index + 1) % STUDENTS_PER_ROUND;

        // Unlock semaphores
        sem_post(shared_access_memory);
        sem_post(semaphores[id_of_ta]);
        int mark = rand() % 11; 
        if (student_number == 9999) {
            random_delay(1,5); 
            printf("TA%d: Accessing the student %d from the data.\n", id_of_ta + 1, student_number);

            random_delay(1, 10); // making 10 submissions
        
            // marking
        
            printf("the TA %d marking the student %d with mark %d.\n", id_of_ta + 1, student_number, mark);
            printf("the TA %d reached the end of list [9999]. Start new cycle.\n", id_of_ta+ 1);
            rounds++;
            continue;
        }

        random_delay(1,5); 
        printf("the TA %d: Accessed student %d from the database.\n", id_of_ta + 1, student_number);

        random_delay(1, 10); 

        
        // marking
        printf("the TA %d marking student %d with mark %d.\n", id_of_ta + 1, student_number, mark);
    
    }

    printf("the TA %d finished marking.\n", id_of_ta + 1);
}

int main() {
    
    srand(time(NULL));

    // Create shared memory
    int share_mem = shm_open(SHARED_MEM_NAME, O_CREAT | O_RDWR, 0666);


    ftruncate(share_mem, sizeof(shared_data_t)); // shared memory size init
    shared_data_t *shared_data = mmap(0, sizeof(shared_data_t), PROT_READ | PROT_WRITE, MAP_SHARED, share_mem, 0);

    // Acess text file database
    FILE *database = fopen("database.txt", "r");


    for (int i = 0; i < STUDENTS_PER_ROUND; i++) {
        fscanf(database, "%d", &shared_data->students[i]);
    }
    fclose(database);

    for (int i = 0; i < NUM_TAS; i++) {
        shared_data->current_index[i] = 0;
    }

    // Create semaphores
    for (int i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        sprintf(sem_name, "%s%d", SEMAPHORE_BASE_NAME, i + 1);
        semaphores[i] = sem_open(sem_name, O_CREAT, 0644, 1);

    }
    shared_access_memory = sem_open("/shared_access", O_CREAT, 0644, 2); // Allow 2 TAs to access

    // Create TA processes
    for (int i = 0; i < NUM_TAS; i++) {
        pid_t pid = fork();
        if (pid == 0) {
            ta_process(i, shared_data);
            exit(0);
        }
    }

    // Wait for all TA's to end
    for (int i = 0; i < NUM_TAS; i++) {
        wait(NULL);
    }

    
    shm_unlink(SHARED_MEM_NAME);
    for (int i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        sprintf(sem_name, "%s%d", SEMAPHORE_BASE_NAME, i + 1);
        sem_close(semaphores[i]);
        sem_unlink(sem_name);
    }
    sem_close(shared_access_memory);
    sem_unlink("/shared the access");

    printf("All the TAs have completed marking.\n");
    return 0;
}

