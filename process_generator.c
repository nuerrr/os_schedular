#include "headers.h"

#define MAX_PROCS 1000

struct Proc { int id, arrival, runtime, priority, memsize; };

static void clearResources(int s)
{
    destroyClk(true);
    _exit(0);
}

int main(int argc, char *argv[])
{
    signal(SIGINT, clearResources);

    /* ---------- read processes.txt ---------- */
    FILE *f = fopen("processes.txt", "r");
    if (!f) { perror("Error: Cannot open processes.txt"); return 1; }

    struct Proc procs[MAX_PROCS];
    int n = 0;
    while (!feof(f) && n < MAX_PROCS) {
        char line[128];
        if (!fgets(line, sizeof line, f)) break;
        if (line[0] == '#' || line[0] == '\n') continue;

        int cnt = sscanf(line, "%d %d %d %d %d",
                         &procs[n].id, &procs[n].arrival,
                         &procs[n].runtime, &procs[n].priority,
                         &procs[n].memsize);
        if (cnt == 5) ++n;                 /* new 5-column format */
        else if (cnt == 4) {               /* old 4-column file  */
            procs[n].memsize = 1;          /* default 1 B        */
            ++n;
        }
    }
    fclose(f);
    if (n == 0) { puts("No processes found in input file!"); return 1; }
    printf("Read %d processes from input file\n", n);

    /* ---------- scheduling choice ---------- */
    int algo, quantum = 2;
    puts("Choose scheduling algorithm:\n"
         "1. Preemptive Highest Priority First (HPF)\n"
         "2. Shortest Job Next (SJN)\n"
         "3. Round Robin (RR)");
    do { printf("Enter choice (1-3): "); fflush(stdout); scanf("%d",&algo); }
    while (algo < 1 || algo > 3);
    if (algo == RR) {
        printf("Enter quantum: "); fflush(stdout);
        scanf("%d",&quantum);
        if (quantum <= 0) quantum = 2;
    }

    /* ---------- fork clock & scheduler ---------- */
    pid_t clk_pid = fork();
    if (clk_pid == 0) {
        execl("./clk.out","clk",NULL);
        perror("execl clk");
        _exit(1);
    }
    
    // Wait for clock to initialize
    sleep(2);
    
    char a_buf[8], q_buf[8], n_buf[8];
    sprintf(a_buf,"%d",algo); 
    sprintf(q_buf,"%d",quantum); 
    sprintf(n_buf,"%d",n);

    pid_t sched_pid = fork();
    if (sched_pid == 0) {
        execl("./scheduler_memory.out","scheduler_memory",a_buf,q_buf,n_buf,NULL);
        perror("execl scheduler");
        _exit(1);
    }

    /* ---------- IPC ---------- */
    initClk();
    printf("Process generator started at time %d\n", getClk());
    int mq;
    while ((mq = msgget(MSGKEY_PROC_GEN_SCHED, IPC_CREAT | 0666)) == -1) {
        perror("msgget"); sleep(1);
    }

    /* ---------- send on arrival ---------- */
    int sent = 0;
    while (sent < n) {
        int now = getClk();
        while (sent < n && procs[sent].arrival <= now) {
            struct msgbuf_proc m = { .mtype = 1 };
            m.id       = procs[sent].id;
            m.arrival  = procs[sent].arrival;
            m.runtime  = procs[sent].runtime;
            m.priority = procs[sent].priority;
            m.memsize  = procs[sent].memsize;
            if (msgsnd(mq, &m, sizeof m - sizeof(long), 0) == -1) {
                perror("msgsnd");
            } else {
                printf("Sent process %d (%dB) at time %d\n",
                       m.id, m.memsize, now);
            }
            ++sent;
        }
        sleep(1);
    }

    /* ---------- wait & cleanup ---------- */
    waitpid(sched_pid, NULL, 0);
    destroyClk(true);
    return 0;
}