#include <unistd.h> 
#include "headers.h"

static int *shm_time = NULL;

static void cleanup(int sig)
{
    if (shm_time) shmdt(shm_time);
    shmctl(shmget(SHKEY, 4, 0666), IPC_RMID, NULL);
    _exit(0);
}

int main(int argc, char *argv[])
{
    signal(SIGINT, cleanup);

    int shmid = shmget(SHKEY, 4, IPC_CREAT | 0666);
    shm_time  = (int *)shmat(shmid, NULL, 0);
    *shm_time = 0;

    printf("Clock starting\n");
    while (1) {
        sleep(1);
        ++*shm_time;
    }
}