#include "headers.h"

/* Global variables */
static struct PCB *ready_q = NULL, *blocked_q = NULL, *running = NULL, *all = NULL;
static int algorithm = HPF, quantum = 2, q_left = 0;
static int total = 0, finished = 0;
static int clk_start = 0, cpu_busy = 0;
static long long sum_wait = 0;
static double sum_WTA = 0.0;
static FILE *logf;

/* Queue functions */
static void push_ready(struct PCB *p) {
    p->next = NULL;
    if (!ready_q) {
        ready_q = p;
    } else {
        struct PCB *cur = ready_q;
        while (cur->next) cur = cur->next;
        cur->next = p;
    }
}

static void push_blocked(struct PCB *p) {
    p->next = blocked_q;
    blocked_q = p;
}

static struct PCB *find(int id) {
    for (struct PCB *p = all; p; p = p->all_next) {
        if (p->id == id) return p;
    }
    return NULL;
}

/* Get highest priority process */
static struct PCB *get_highest_priority() {
    if (!ready_q) return NULL;
    
    struct PCB *best = ready_q;
    for (struct PCB *p = ready_q->next; p; p = p->next) {
        if (p->priority < best->priority || 
            (p->priority == best->priority && p->arrival < best->arrival)) {
            best = p;
        }
    }
    return best;
}

/* Get shortest job */
static struct PCB *get_shortest_job() {
    if (!ready_q) return NULL;
    
    struct PCB *best = ready_q;
    for (struct PCB *p = ready_q->next; p; p = p->next) {
        if (p->remaining_time < best->remaining_time) {
            best = p;
        }
    }
    return best;
}

/* Finish process */
static void finishProcess(struct PCB *p) {
    if (p->state == FINISHED) return;
    
    int now = getClk();
    p->state = FINISHED;
    finished++;

    if (p->mem_address != -1) {
        buddy_free(p->mem_address, p->mem_alloc_size, p->id);
    }

    int TA = now - p->arrival;
    double WTA = (double)TA / p->runtime;
    sum_WTA += WTA;
    sum_wait += p->waiting_time;

    fprintf(logf, "At time %d process %d finished arr %d total %d wait %d TA %d WTA %.2f\n",
            now, p->id, p->arrival, p->runtime, p->waiting_time, TA, WTA);
    fflush(logf);

    if (p == running) running = NULL;
}

/* Unblock processes waiting for memory */
static void try_unblock(void) {
    struct PCB *prev = NULL;
    struct PCB *curr = blocked_q;
    
    while (curr) {
        int alloc_size;
        int addr = buddy_malloc(curr->memsize, curr->id, &alloc_size);
        if (addr != -1) {
            curr->mem_address = addr;
            curr->mem_alloc_size = alloc_size;
            curr->state = READY;
            fprintf(logf, "At time %d allocated %dB for %d @%d (unblock)\n",
                    getClk(), alloc_size, curr->id, addr);
            fflush(logf);
            
            // Remove from blocked list
            if (prev) prev->next = curr->next;
            else blocked_q = curr->next;
            
            // Add to ready queue
            struct PCB *tmp = curr->next;
            push_ready(curr);
            curr = tmp;
        } else {
            prev = curr;
            curr = curr->next;
        }
    }
}

/* Main scheduler */
int main(int argc, char* argv[]) {
    initClk();
    clk_start = getClk();
    
    if (argc >= 4) {
        algorithm = atoi(argv[1]);
        quantum = atoi(argv[2]);
        total = atoi(argv[3]);
    }
    if (algorithm == RR && quantum <= 0) {
        fprintf(stderr, "Bad quantum\n");
        exit(1);
    }

    // Create message queues
    int mq_gen = msgget(MSGKEY_PROC_GEN_SCHED, IPC_CREAT | 0666);
    int mq_proc = msgget(MSGKEY_PROC_SCHED, IPC_CREAT | 0666);
    if (mq_gen == -1 || mq_proc == -1) {
        perror("msgget");
        exit(1);
    }

    // Open log file
    logf = fopen("scheduler.log", "w");
    if (!logf) {
        perror("fopen scheduler.log");
        exit(1);
    }
    fprintf(logf, "Scheduler started at time %d\n", getClk());
    fflush(logf);
    
    // Initialize buddy allocator
    init_buddy_allocator();

    int last_clk = getClk();
    fprintf(logf, "Entering main loop at time %d\n", last_clk);
    fflush(logf);

    while (finished < total) {
        int now = getClk();
        int elapsed = now - last_clk;
        
        // Process new arrivals
        struct msgbuf_proc m;
        while (msgrcv(mq_gen, &m, sizeof(m) - sizeof(long), 0, IPC_NOWAIT) != -1) {
            fprintf(logf, "Received process %d at time %d\n", m.id, now);
            fflush(logf);
            
            struct PCB *p = calloc(1, sizeof(*p));
            if (!p) {
                perror("calloc");
                continue;
            }
            
            p->id = m.id;
            p->arrival = m.arrival;
            p->runtime = m.runtime;
            p->priority = m.priority;
            p->remaining_time = m.runtime;
            p->memsize = m.memsize;
            p->mem_address = -1;
            p->mem_alloc_size = 0;
            p->pid = -1;
            p->state = READY;
            p->waiting_time = 0;
            p->all_next = all;
            all = p;

            // Allocate memory
            int alloc_size;
            int addr = buddy_malloc(p->memsize, p->id, &alloc_size);
            if (addr == -1) {
                p->state = BLOCKED;
                push_blocked(p);
                fprintf(logf, "At time %d process %d blocked (%dB)\n", now, p->id, p->memsize);
                fflush(logf);
            } else {
                p->mem_address = addr;
                p->mem_alloc_size = alloc_size;
                push_ready(p);
                fprintf(logf, "At time %d allocated %dB for %d @%d\n", now, alloc_size, p->id, addr);
                fflush(logf);
            }
        }

        // Process finish messages
        struct msgbuf_finish fm;
        while (msgrcv(mq_proc, &fm, sizeof(fm) - sizeof(long), 0, IPC_NOWAIT) != -1) {
            fprintf(logf, "Received finish for process %d\n", fm.id);
            fflush(logf);
            struct PCB *p = find(fm.id);
            if (p && p->state != FINISHED) {
                finishProcess(p);
            }
        }

        // Reap zombies
        int status;
        pid_t pid;
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            fprintf(logf, "Reaped process %d\n", pid);
            fflush(logf);
            for (struct PCB *p = all; p; p = p->all_next) {
                if (p->pid == pid && p->state != FINISHED) {
                    finishProcess(p);
                    break;
                }
            }
        }

        // Update running process
        if (running && elapsed > 0) {
            running->remaining_time -= elapsed;
            cpu_busy += elapsed;
            
            if (running->remaining_time <= 0) {
                finishProcess(running);
            } else if (algorithm == RR) {
                q_left -= elapsed;
                if (q_left <= 0) {
                    kill(running->pid, SIGSTOP);
                    running->state = READY;
                    push_ready(running);
                    running = NULL;
                }
            }
        }

        // Update waiting times
        for (struct PCB *p = ready_q; p; p = p->next) {
            p->waiting_time += elapsed;
        }
        for (struct PCB *p = blocked_q; p; p = p->next) {
            p->waiting_time += elapsed;
        }

        // Schedule if CPU is idle
        if (!running && ready_q) {
            try_unblock();
            
            struct PCB *p = NULL;
            switch (algorithm) {
                case HPF:
                    p = get_highest_priority();
                    break;
                case SJN:
                    p = get_shortest_job();
                    break;
                case RR:
                    p = ready_q;  // FIFO
                    break;
                default:
                    p = ready_q;
            }
            
            if (p) {
                // Remove from ready queue
                if (p == ready_q) {
                    ready_q = ready_q->next;
                } else {
                    struct PCB *prev = ready_q;
                    while (prev->next != p) prev = prev->next;
                    prev->next = p->next;
                }
                p->next = NULL;

                if (p->pid == -1) {
                    // New process
                    pid_t pid = fork();
                    if (pid == 0) {
                        char id_str[16], runtime_str[16];
                        sprintf(id_str, "%d", p->id);
                        sprintf(runtime_str, "%d", p->runtime);
                        execl("./process.out", "process", id_str, runtime_str, NULL);
                        perror("execl");
                        _exit(1);
                    }
                    p->pid = pid;
                    p->start_time = now;
                    fprintf(logf, "At time %d process %d started (priority %d)\n", 
                            now, p->id, p->priority);
                    fflush(logf);
                } else {
                    // Resuming existing process
                    kill(p->pid, SIGCONT);
                    fprintf(logf, "At time %d process %d resumed (priority %d)\n", 
                            now, p->id, p->priority);
                    fflush(logf);
                }
                
                p->state = RUNNING;
                p->last_run_time = now;
                running = p;
                q_left = quantum;
            }
        }
        
        last_clk = now;
        sleep(1);
    }

    // Write performance summary
    int sim_time = getClk() - clk_start;
    FILE *perf = fopen("scheduler.perf", "w");
    if (perf) {
        fprintf(perf, "CPU utilization = %.2f %%\n", 
                sim_time ? (cpu_busy * 100.0 / sim_time) : 0);
        fprintf(perf, "Avg WTA = %.2f\n", total ? (sum_WTA / total) : 0);
        fprintf(perf, "Avg Waiting = %.2f\n", total ? ((double)sum_wait / total) : 0);
        fclose(perf);
    }

    // Cleanup
    cleanup_buddy_allocator();
    fclose(logf);
    destroyClk(true);
    return 0;
}