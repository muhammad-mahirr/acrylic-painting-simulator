
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <string.h>


#define RESET   "\033[0m"
#define RED     "\033[1;31m"
#define GREEN   "\033[1;32m"
#define YELLOW  "\033[1;33m"
#define BLUE    "\033[1;34m"
#define CYAN    "\033[1;36m"
#define MAGENTA "\033[1;35m"


#define NUM_ARTISTS 4
#define PAINTING_TIME 5
#define DRYING_TIME 5

sem_t artist_turn[NUM_ARTISTS];
pthread_mutex_t progress_mutex = PTHREAD_MUTEX_INITIALIZER;

char section_status[NUM_ARTISTS][20];
int completed_sections = 0;

typedef struct {
    int artist_id;
    int section_id;
} Artist;

int preparation_stage(void);
int painting_stage(void);
int finishing_stage(void);
int run_stage(const char *name, int (*stage_function)(void));
void *artist_work(void *arg);
void display_progress(void);

void display_progress(void)
{
    printf(BLUE"\n========== PAINTING PROGRESS ==========\n"RESET);

    for (int i = 0; i < NUM_ARTISTS; i++) {
        printf("Section %d: %s\n",
               i + 1, section_status[i]);
    }

    printf(CYAN"Completed sections: %d/%d\n"RESET,
           completed_sections, NUM_ARTISTS);

    printf(BLUE"=======================================\n"RESET);
}

void *artist_work(void *arg)
{
    Artist *artist = (Artist *)arg;

    int id = artist->artist_id;
    int section = artist->section_id;

    while (sem_wait(&artist_turn[id]) == -1) {
        if (errno != EINTR) {
            perror("sem_wait");
            return NULL;
        }
    }


    pthread_mutex_lock(&progress_mutex);

    strcpy(section_status[section], "In Progress");

    pthread_mutex_unlock(&progress_mutex);

    printf(YELLOW"\nArtist %d is painting Section %d.\n"RESET,
           id + 1, section + 1);

    sleep(PAINTING_TIME);

    printf(GREEN"Artist %d completed Section %d.\n"RESET,
           id + 1, section + 1);


    pthread_mutex_lock(&progress_mutex);

    strcpy(section_status[section], "Completed");
    completed_sections++;

    display_progress();

    pthread_mutex_unlock(&progress_mutex);


    printf("Section %d: Paint is drying...\n",
           section + 1);

    sleep(DRYING_TIME);

    printf("Section %d: Paint is dry.\n",
           section + 1);


    if (id + 1 < NUM_ARTISTS) {
        sem_post(&artist_turn[id + 1]);
    }

    return NULL;
}


int preparation_stage(void)
{
    printf(BLUE"\n========== PREPARATION STAGE ==========\n"RESET);

    printf("Process ID: %d\n", getpid());
    printf("Parent Process ID: %d\n", getppid());

    printf("Preparing canvas...\n");
    sleep(1);
    printf("Preparing brushes and acrylic paints...\n");
    sleep(1);
    printf("Dividing artwork into %d sections...\n",
           NUM_ARTISTS);
           sleep(4);

    printf(GREEN"Preparation completed!\n"RESET);

    return 0;
}


int painting_stage(void)
{
    printf(BLUE"\n========== PAINTING STAGE ==========\n"RESET);

    printf("Process ID: %d\n", getpid());

    pthread_t artists[NUM_ARTISTS];
    Artist artist_data[NUM_ARTISTS];

    int initialized = 0;


    for (int i = 0; i < NUM_ARTISTS; i++) {
        strcpy(section_status[i], "Waiting");
    }

    completed_sections = 0;


    for (int i = 0; i < NUM_ARTISTS; i++) {
        if (sem_init(&artist_turn[i], 0,
                     (i == 0) ? 1 : 0) == -1) {
            perror("sem_init");

            for (int j = 0; j < initialized; j++) {
                sem_destroy(&artist_turn[j]);
            }

            return 1;
        }

        initialized++;
    }

    printf("Creating %d artist threads...\n", NUM_ARTISTS);
    sleep(5);

    int created = 0;
    int creation_failed = 0;


    for (int i = 0; i < NUM_ARTISTS; i++) {

        artist_data[i].artist_id = i;
        artist_data[i].section_id = i;

        int result = pthread_create(
            &artists[i],
            NULL,
            artist_work,
            &artist_data[i]
        );

        if (result != 0) {
            fprintf(stderr,
                    "Thread creation failed: %s\n",
                    strerror(result));

            creation_failed = 1;
            break;
        }

        created++;
    }


    for (int i = 0; i < created; i++) {
        int result = pthread_join(artists[i], NULL);

        if (result != 0) {
            fprintf(stderr,
                    "Thread joining failed: %s\n",
                    strerror(result));

            creation_failed = 1;
        }
    }


    for (int i = 0; i < NUM_ARTISTS; i++) {
        sem_destroy(&artist_turn[i]);
    }

    pthread_mutex_destroy(&progress_mutex);

    if (creation_failed) {
        return 1;
    }

    printf(GREEN"\nAll artists have completed their work!\n"RESET);

    return 0;
}


int finishing_stage(void)
{
    printf(BLUE"\n========== FINISHING STAGE ==========\n"RESET);

    printf("Process ID: %d\n", getpid());

    printf("Inspecting completed artwork...\n");
    sleep(3);
    printf("Checking all painted sections...\n");
    sleep(5);
    printf("Applying final touches...\n");
    sleep(3);

    printf(GREEN"Artwork successfully completed!\n"RESET);

    return 0;
}


int run_stage(const char *name,
              int (*stage_function)(void))
{
    printf("\nStarting %s process...\n", name);
    sleep(3);

    fflush(NULL);

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {

        int result = stage_function();

        fflush(NULL);

        _exit(result == 0 ? EXIT_SUCCESS : EXIT_FAILURE);
    }


    int status;

    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return 1;
        }
    }

    if (WIFEXITED(status) &&
        WEXITSTATUS(status) == EXIT_SUCCESS) {

        printf("\n%s process completed successfully.\n",
               name);

        return 0;
    }

    printf("\n%s process failed.\n", name);

    return 1;
}

int main(void)
{

    system("clear");

    setvbuf(stdout, NULL, _IONBF, 0);



void display_logo(void)
{
    printf(CYAN);

    printf("                                                0\n");
    printf("                                               00\n");
    printf("                                              00\n");
    printf("                                             00\n");
    printf("           000000000000                     000\n");
    printf("       00000000000000000000                000\n");
    printf("     00000     0000     00000            0000\n");
    printf("   0000000     0000     0000000         0000\n");
    printf("  0000000000 000000000000000000       00000\n");
    printf(" 000    000000000000000000000000     000 0\n");
    printf(" 000     0000000000000000000000     00000\n");
    printf("0000    00000000000000000000000     0000\n");
    printf("00000000000000000000000000000      000\n");
    printf("000000000000000000000000       000000\n");
    printf("0000     0000000000000        0000000\n");
    printf(" 000     0000000000000       0000000\n");
    printf("  000   00000000000000    00000000\n");
    printf("   00000000    000000000\n");
    printf("    000000     0000000000\n");
    printf("      00000   00000000000\n");
    printf("         000000000000000\n");
    printf("              00000\n");

    printf(RESET);
}




void display_text1(void)
{
    printf(CYAN);

    printf("   ▄████████  ▄████████    ▄████████ ▄██   ▄    ▄█        ▄█   ▄████████\n");
    printf("  ███    ███ ███    ███   ███    ███ ███   ██▄ ███       ███  ███    ███\n");
    printf("  ███    ███ ███    █▀    ███    ███ ███▄▄▄███ ███       ███▌ ███    █▀\n");
    printf("  ███    ███ ███         ▄███▄▄▄▄██▀ ▀▀▀▀▀▀███ ███       ███▌ ███\n");
    printf("▀███████████ ███        ▀▀███▀▀▀▀▀   ▄██   ███ ███       ███▌ ███\n");
    printf("  ███    ███ ███    █▄  ▀███████████ ███   ███ ███       ███  ███    █▄\n");
    printf("  ███    ███ ███    ███   ███    ███ ███   ███ ███▌    ▄ ███  ███    ███\n");
    printf("  ███    █▀  ████████▀    ███    ███  ▀█████▀  █████▄▄██ █▀   ████████▀\n");
    printf("                          ███    ███           ▀\n");

    printf(RESET);
}


void display_text2(void)
{
    printf(CYAN);

    printf("█▀▀▄  ▄▄▄  ▀ ▄▄▄  ▄█▄  ▀ ▄▄▄   ▄▄▄     ▄▀▀▀ ▀ ▄▄▄▄  ▄  ▄ █  ▄▄▄  ▄█▄   ▄▄  ▄ ▄▄\n");
    printf("█▀▀  █  █  █ █  █  █   █ █  █ █  █      ▀▀▄ █ █ █ █ █  █ █ █  █   █   █  █ █▀\n");
    printf("▀     ▀▀▀▀ ▀ ▀  ▀   ▀▀ ▀ ▀  ▀  ▀▀█     ▀▀▀  ▀ ▀ ▀ ▀  ▀▀▀ ▀  ▀▀▀▀   ▀▀  ▀▀  ▀\n");
    printf("                               ▀▀\n");

    printf(RESET);
}



display_logo();
printf("\n");
display_text1();
printf("\n");
display_text2();
sleep(2);
printf("\n");

    printf(CYAN"Main Process ID: %d\n"RESET, getpid());


    if (run_stage("Preparation",
                  preparation_stage) != 0) {
        return EXIT_FAILURE;
    }


    if (run_stage("Painting",
                  painting_stage) != 0) {
        return EXIT_FAILURE;
    }


    if (run_stage("Finishing",
                  finishing_stage) != 0) {
        return EXIT_FAILURE;
    }

    printf("\n========================================\n");
    printf("       PROJECT COMPLETED SUCCESSFULLY\n");
    printf("========================================\n");

    return EXIT_SUCCESS;
}
