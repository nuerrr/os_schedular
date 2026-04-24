#ifndef HEADERS_H
#define HEADERS_H

#define _XOPEN_SOURCE 700

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/msg.h>
#include <sys/wait.h>
#include <stdbool.h>

/* ─── IPC keys ───────────────────────────────────────────────────────── */
#define SHKEY                    300
#define MSGKEY_PROC_GEN_SCHED    400   /* generator ➜ scheduler */
#define MSGKEY_PROC_SCHED        500   /* child     ➜ scheduler */

/* ─── process states ──────────────────────────────────────────────────── */
#define RUNNING   0
#define READY     1
#define BLOCKED   2
#define FINISHED  3

/* ─── scheduling algorithms ───────────────────────────────────────────── */
#define HPF  1
#define SJN  2
#define RR   3

/* ─── message buffers ─────────────────────────────────────────────────── */
struct msgbuf_proc {
    long mtype;
    int  id, arrival, runtime, priority;
    int  memsize;                      /* Memory size */
};
struct msgbuf_finish { long mtype; int pid, id; };

/* ─── PCB ─────────────────────────────────────────────────────────────── */
struct PCB {
    int id, pid;
    int arrival, runtime, priority;
    int remaining_time, waiting_time;
    int state;
    int start_time, finish_time, last_run_time;

    int memsize;                       /* Requested memory size */
    int mem_alloc_size;                /* Actual allocated size */
    int mem_address;                   /* Memory address */

    struct PCB *next;      /* ready queue linkage  */
    struct PCB *all_next;  /* global list linkage */
};

/* ─── buddy allocator interface ───────────────────────────────────────── */
void init_buddy_allocator(void);
int  buddy_malloc(int size, int pid, int *alloc_size);
void buddy_free(int addr, int size, int pid);
void cleanup_buddy_allocator(void);

/* ─── shared clock helpers ────────────────────────────────────────────── */
static int *shmaddr = NULL;

static inline int getClk(void) {
    if (!shmaddr) {
        int shmid = shmget(SHKEY, 4, 0444);
        while (shmid == -1) {
            sleep(1);
            shmid = shmget(SHKEY, 4, 0444);
        }
        shmaddr = (int *)shmat(shmid, NULL, 0);
    }
    return *shmaddr; 
}

static inline void initClk(void) {
    // Just ensure shmaddr is initialized
    getClk();
}

static inline void destroyClk(bool terminateAll)
{
    if (shmaddr) {
        shmdt(shmaddr);
        shmaddr = NULL;
    }
    if (terminateAll) {
        // Cleanup message queues
        int mq_gen = msgget(MSGKEY_PROC_GEN_SCHED, 0666);
        if (mq_gen != -1) msgctl(mq_gen, IPC_RMID, NULL);
        
        int mq_proc = msgget(MSGKEY_PROC_SCHED, 0666);
        if (mq_proc != -1) msgctl(mq_proc, IPC_RMID, NULL);
        
        // Kill process group
        kill(0, SIGTERM);
    }
}

#endif /* HEADERS_H */