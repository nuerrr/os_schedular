#include "headers.h"

/* â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ global vars â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ */
static struct PCB *ready_queue     = NULL;
static struct PCB *running_process = NULL;
static struct PCB *all_processes   = NULL;

static int algorithm   = HPF;
static int quantum     = 2;
static int q_left      = 0;
static int total_procs = 0;
static int finished    = 0;

static FILE *sched_log = NULL;

/* â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ prototypes â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ */
static void addToReady   (struct PCB *p);
static struct PCB *findProcessById(int id);
static void finishProcess(struct PCB *p);

/* â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ main â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ */
int main(int argc, char *argv[])
{
    initClk();

    /* argv: <algo> <quantum> <count>  (generator passes them) */
    if (argc >= 4) {
        algorithm   = atoi(argv[1]);
        quantum     = atoi(argv[2]);
        total_procs = atoi(argv[3]);
    }
    if (algorithm == RR && quantum <= 0) { puts("Bad quantum"); exit(1); }

    int mq_gen  = msgget(MSGKEY_PROC_GEN_SCHED, IPC_CREAT | 0666);
    int mq_proc = msgget(MSGKEY_PROC_SCHED    , IPC_CREAT | 0666);
    if (mq_gen == -1 || mq_proc == -1) { perror("msgget"); exit(1); }

    sched_log = fopen("scheduler.log", "w");
    fprintf(sched_log,"#At time x process y state arr w total z remain y wait k\n");

    printf("Scheduler started with algorithm %d at time %d\n",
           algorithm, getClk());

    int last_clk = getClk();

    while (finished < total_procs) {

        /* 1) new processes from generator */
        struct msgbuf_proc m;
        while (msgrcv(mq_gen, &m, sizeof(m) - sizeof(long), 0, IPC_NOWAIT) != -1)
        {
            struct PCB *p = calloc(1, sizeof *p);
            p->id       = m.id;
            p->arrival  = m.arrival;
            p->runtime  = m.runtime;
            p->priority = m.priority;
            p->remaining_time = m.runtime;
            p->pid      = -1;           /* not forked yet */
            p->state    = READY;
            p->all_next = all_processes;
            all_processes = p;
            addToReady(p);
            printf("Process %d added to ready queue at time %d\n", p->id, getClk());
        }

        /* 2) finish messages from children */
        struct msgbuf_finish f;
        while (msgrcv(mq_proc, &f, sizeof(f) - sizeof(long), 0, IPC_NOWAIT) != -1)
        {
            struct PCB *p = findProcessById(f.id);
            if (p && p->state != FINISHED) finishProcess(p);
        }

        /* 3) reap any child that exited without a message (safety) */
        int st; pid_t kid;
        while ((kid = waitpid(-1, &st, WNOHANG)) > 0) {
            for (struct PCB *p = all_processes; p; p = p->all_next)
                if (p->pid == kid && p->state != FINISHED) { finishProcess(p); break; }
        }

        /* 4) round-robin quantum countdown */
        if (algorithm == RR && running_process && getClk() > last_clk) {
            --q_left;
            if (q_left <= 0) {
                kill(running_process->pid, SIGSTOP);
                running_process->state = READY;
                addToReady(running_process);
                running_process = NULL;
            }
        }
        last_clk = getClk();

        /* 5) if CPU idle start / resume next */
        if (!running_process && ready_queue) {
            struct PCB *p = ready_queue;
            ready_queue = ready_queue->next;
            p->next = NULL;

            if (p->pid == -1) {                 /* start new child */
                pid_t pid = fork();
                if (pid == 0) {
                    char idb[16], runb[16];
                    sprintf(idb, "%d", p->id);
                    sprintf(runb, "%d", p->runtime);
                    execl("./process.out", "process", idb, runb, NULL);
                    perror("execl"); _exit(1);
                }
                p->pid        = pid;
                p->start_time = getClk();
                fprintf(sched_log,
                        "At time %d process %d started arr %d total %d remain %d wait %d\n",
                        getClk(), p->id, p->arrival, p->runtime,
                        p->remaining_time, p->waiting_time);
            } else {                            /* resume stopped child */
                kill(p->pid, SIGCONT);
                fprintf(sched_log,
                        "At time %d process %d resumed arr %d total %d remain %d wait %d\n",
                        getClk(), p->id, p->arrival, p->runtime,
                        p->remaining_time, p->waiting_time);
            }
            p->state = RUNNING;
            p->last_run_time = getClk();
            running_process = p;
            q_left = quantum;
        }

        /* 6) increment waiting time of all ready processes */
        for (struct PCB *q = ready_queue; q; q = q->next) ++q->waiting_time;

        usleep(100000);         /* 0.1 s loop sleep */
    }

    puts("All processes finished â€“ scheduler exiting.");
    fclose(sched_log);
    destroyClk(true);
    return 0;
}

/* â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ helpers â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€â”€ */
static void addToReady(struct PCB *p)
{
    p->next = NULL;
    if (!ready_queue) { ready_queue = p; return; }
    struct PCB *cur = ready_queue;
    while (cur->next) cur = cur->next;
    cur->next = p;
}

static struct PCB *findProcessById(int id)
{
    for (struct PCB *p = all_processes; p; p = p->all_next)
        if (p->id == id) return p;
    return NULL;
}

static void finishProcess(struct PCB *p)
{
    int now = getClk();
    p->remaining_time -= now - p->last_run_time;
    p->state  = FINISHED;
    ++finished;

    fprintf(sched_log,
            "At time %d process %d finished arr %d total %d remain 0 wait %d "
            "TA %d WTA %.2f\n",
            now, p->id, p->arrival, p->runtime, p->waiting_time,
            now - p->arrival, (double)(now - p->arrival) / p->runtime);

    if (p == running_process) running_process = NULL;
}