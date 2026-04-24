#include "headers.h"

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <id> <runtime>\n", argv[0]);
        exit(1);
    }
    int id      = atoi(argv[1]);
    int runtime = atoi(argv[2]);
    if (id <= 0 || runtime <= 0) { 
        fputs("Process: bad args\n", stderr); 
        exit(1); 
    }

    initClk();
    printf("Process %d starting with runtime %d at time %d\n",
           id, runtime, getClk());

    int start_time = getClk();
    while (getClk() < start_time + runtime) {
        sleep(1);
    }

    printf("Process %d completed at time %d\n", id, getClk());

    /* notify scheduler */
    int mq = msgget(MSGKEY_PROC_SCHED, 0666);
    struct msgbuf_finish m = { .mtype = 1, .pid = getpid(), .id = id };
    if (mq != -1) msgsnd(mq, &m, sizeof(m) - sizeof(long), 0);

    destroyClk(false);
    return 0;
}