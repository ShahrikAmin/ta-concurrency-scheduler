#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <semaphore.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <time.h>

#define NUM_TAS 5
#define NUM_ROUNDS 3
#define DATABASE "database.txt"
#define STUDENTS_PER_ROUND 20

sem_t *semaphores[NUM_TAS];



// Random delay function
void add_delay(int min_time, int max_time) {
    int delay_duration = rand() % (max_time - min_time + 1) + min_time;
    sleep(delay_duration);
}

// TA process function (renamed from teaching_assistant)
void ta_function(int ta_id) {
    int current_round = 0, student_index = 0;
    char output_filename[20];
    snprintf(output_filename, sizeof(output_filename), "TA%d.txt", ta_id + 1);

    // Open output file for TA
    FILE *log_file = fopen(output_filename, "w");

    printf("TA%d: Starting the marking process.\n", ta_id + 1);

    while (current_round < NUM_ROUNDS) {
        // Lock semaphores for current TA and the next TA
        sem_wait(semaphores[ta_id]);
        sem_wait(semaphores[(ta_id + 1) % NUM_TAS]);

        // Access the data file (formerly database)
        FILE *data_file = fopen(DATABASE, "r");

        // Read the current student entry
        int current_student = 0, line_num = 0;
        while (fscanf(data_file, "%d", &current_student) != EOF) {
            if (line_num == student_index) break;
            line_num++;
        }
        fclose(data_file);

        int mark = rand() % 11;

        if (current_student == 9999 || student_index >= STUDENTS_PER_ROUND) {
            add_delay(1, 5);
            printf("TA%d: Accessed student %d from the data.\n", ta_id + 1, current_student);
            add_delay(1, 10);

            fprintf(log_file, "Student %d: %d\n", current_student, mark);
            fflush(log_file);
            printf("TA%d: Marked student %d with grade %d.\n", ta_id + 1, current_student, mark);
            printf("TA%d: End of student list. Restarting...\n", ta_id + 1);
            student_index = 0;  // Reset to the first student
            current_round++;
            sem_post(semaphores[ta_id]);
            sem_post(semaphores[(ta_id + 1) % NUM_TAS]);
            continue;  // Move to next iteration of the loop
        }

        add_delay(1, 5);  // Simulate a delay
        printf("TA%d: Accessed student %d from the data.\n", ta_id + 1, current_student);

        // Release semaphores
        sem_post(semaphores[ta_id]);
        sem_post(semaphores[(ta_id + 1) % NUM_TAS]);

        // Simulate marking delay
        add_delay(1, 10);  

        // Write the mark to TA's output file
        fprintf(log_file, "Student %d: %d\n", current_student, mark);
        fflush(log_file);

        printf("TA%d: Marked student %d with grade %d.\n", ta_id + 1, current_student, mark);

        // Move to the next student
        student_index++;
    }

    printf("TA%d: Finished the marking process.\n", ta_id + 1);
    fclose(log_file);
    exit(EXIT_SUCCESS);
}

int main() {
    pid_t process_ids[NUM_TAS];
    int i;

    srand(time(NULL));  // Seed the random number generator

    // Cleanup any old semaphores from previous runs
    for (i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        snprintf(sem_name, sizeof(sem_name), "sem%d", i + 1);
        sem_unlink(sem_name);  // Remove old semaphores
    }

    // Create semaphores for each TA
    for (i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        snprintf(sem_name, sizeof(sem_name), "sem%d", i + 1);
        semaphores[i] = sem_open(sem_name, O_CREAT | O_EXCL, 0644, 1);
    }

    // Fork child processes for each TA
    for (i = 0; i < NUM_TAS; i++) {
        if ((process_ids[i] = fork()) == 0) {
            ta_function(i);  // Child process executes TA function
        }
    }

    // Wait for all TA processes to complete
    for (i = 0; i < NUM_TAS; i++) {
        waitpid(process_ids[i], NULL, 0);
    }

    // Clean up the semaphores
    for (i = 0; i < NUM_TAS; i++) {
        char sem_name[20];
        snprintf(sem_name, sizeof(sem_name), "sem%d", i + 1);
        sem_unlink(sem_name);
    }

    printf("All TAs have finished their marking tasks.\n");
    return 0;
}
