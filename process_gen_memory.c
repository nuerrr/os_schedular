#include "headers.h"

// Updated PCB structure for memory allocation
struct PCB_Memory {
    int id;
    int pid;
    int arrival;
    int runtime;
    int priority;
    int memsize;  // NEW: Memory size field
    int mem_address; // NEW: Allocated memory address
    int remaining_time;
    int waiting_time;
    int state;
    int start_time;
    int finish_time;
    int last_run_time;
    struct PCB_Memory* next;
};

void clearResources(int);
void readProcessFile(struct PCB_Memory** processes, int* count);

int main(int argc, char * argv[])
{
    signal(SIGINT, clearResources);

    // 1. Read the input files.
    struct PCB_Memory* processes = NULL;
    int process_count = 0;
    readProcessFile(&processes, &process_count);
    
    if (process_count == 0) {
        printf("No processes found in input file!\n");
        return 1;
    }

    // 2. Ask the user for the chosen scheduling algorithm and its parameters
    int algorithm;
    int quantum = 0;
    
    printf("Choose scheduling algorithm:\n");
    printf("1. Preemptive Highest Priority First (HPF)\n");
    printf("2. Shortest Job Next (SJN)\n");
    printf("3. Round Robin (RR)\n");
    printf("Enter choice (1-3): ");
    
    if (scanf("%d", &algorithm) != 1 || algorithm < 1 || algorithm > 3) {
        printf("Invalid algorithm choice! Must be 1, 2, or 3.\n");
        free(processes);
        return 1;
    }
    
    if (algorithm == RR) {
        printf("Enter time quantum for Round Robin: ");
        if (scanf("%d", &quantum) != 1 || quantum <= 0) {
            printf("Invalid quantum! Must be a positive integer.\n");
            free(processes);
            return 1;
        }
    }

    // 3. Initiate and create the scheduler and clock processes.
    pid_t clk_pid, sched_pid;
    
    // Create clock process
    clk_pid = fork();
    if (clk_pid == -1) {
        perror("Error forking clock process");
        free(processes);
        exit(1);
    }
    if (clk_pid == 0) {
        execl("./clk.out", "clk", NULL);
        perror("Error executing clock");
        exit(1);
    }

    // Create scheduler process
    sched_pid = fork();
    if (sched_pid == -1) {
        perror("Error forking scheduler process");
        kill(clk_pid, SIGKILL);
        free(processes);
        exit(1);
    }
    if (sched_pid == 0) {
        char alg_str[10], quantum_str[10], count_str[10];
        sprintf(alg_str, "%d", algorithm);
        sprintf(quantum_str, "%d", quantum);
        sprintf(count_str, "%d", process_count);
        execl("./scheduler_memory.out", "scheduler_memory", alg_str, quantum_str, count_str, NULL);
        perror("Error executing scheduler");
        exit(1);
    }

    // 4. Use this function after creating the clock process to initialize clock
    initClk();
    
    // Create message queue for communication with scheduler
    int msgq_id = msgget(MSGKEY_PROC_GEN_SCHED, IPC_CREAT | 0666);
    if (msgq_id == -1) {
        perror("Error creating message queue");
        kill(clk_pid, SIGKILL);
        kill(sched_pid, SIGKILL);
        free(processes);
        exit(1);
    }

    // Get start time
    printf("Process generator started at time %d\n", getClk());
    
    // 5. Create a data structure for processes and provide it with its parameters.
    // 6. Send the information to the scheduler at the appropriate time.
    int sent_processes = 0;
    
    while (sent_processes < process_count) {
        int current_time = getClk();
        
        // Check if any processes should arrive at current time
        for (int i = 0; i < process_count; i++) {
            if (processes[i].arrival == current_time && processes[i].state == -1) {
                // Send process to scheduler (including memory size)
                struct msgbuf_proc_memory {
                    long mtype;
                    int id;
                    int arrival;
                    int runtime;
                    int priority;
                    int memsize;  // NEW: Memory size field
                } msg;
                
                msg.mtype = 1;
                msg.id = processes[i].id;
                msg.arrival = processes[i].arrival;
                msg.runtime = processes[i].runtime;
                msg.priority = processes[i].priority;
                msg.memsize = processes[i].memsize;
                
                if (msgsnd(msgq_id, &msg, sizeof(msg) - sizeof(long), 0) == -1) {
                    perror("Error sending message to scheduler");
                    clearResources(0);
                    exit(1);
                }
                
                processes[i].state = READY;
                sent_processes++;
                printf("Sent process %d (memsize=%d) to scheduler at time %d\n", 
                       processes[i].id, processes[i].memsize, current_time);
            }
        }
        
        // Small delay to avoid busy waiting
        usleep(100000); // 0.1 second
    }

    // Wait for scheduler to finish
    int status;
    waitpid(sched_pid, &status, 0);
    
    // 7. Clear clock resources
    free(processes);
    destroyClk(true);
    return 0;
}

void readProcessFile(struct PCB_Memory** processes, int* count) {
    FILE* file = fopen("processes.txt", "r");
    if (!file) {
        printf("Error: Cannot open processes.txt\n");
        return;
    }

    char line[256];
    *count = 0;
    
    // Count non-comment lines first
    while (fgets(line, sizeof(line), file)) {
        // Skip empty lines and comments
        if (line[0] != '#' && strlen(line) > 1) {
            // Check if line contains at least some non-whitespace
            bool has_content = false;
            for (int i = 0; line[i]; i++) {
                if (line[i] != ' ' && line[i] != '\t' && line[i] != '\n') {
                    has_content = true;
                    break;
                }
            }
            if (has_content) {
                (*count)++;
            }
        }
    }

    if (*count == 0) {
        printf("No valid processes found in input file!\n");
        fclose(file);
        return;
    }

    // Allocate memory for processes
    *processes = (struct PCB_Memory*)malloc((*count) * sizeof(struct PCB_Memory));
    if (!*processes) {
        printf("Error: Memory allocation failed!\n");
        fclose(file);
        *count = 0;
        return;
    }
    
    // Reset file pointer and read data
    rewind(file);
    int index = 0;
    
    while (fgets(line, sizeof(line), file) && index < *count) {
        if (line[0] != '#' && strlen(line) > 1) {
            struct PCB_Memory* proc = &((*processes)[index]);
            
            // Parse the line: id arrival runtime priority memsize
            int parsed = sscanf(line, "%d\t%d\t%d\t%d\t%d", 
                               &proc->id, &proc->arrival, &proc->runtime, 
                               &proc->priority, &proc->memsize);
            
            if (parsed == 5) {
                // Validate parsed values
                if (proc->id <= 0 || proc->arrival < 0 || proc->runtime <= 0 || 
                    proc->priority < 0 || proc->priority > 10 ||
                    proc->memsize <= 0 || proc->memsize > 256) {
                    printf("Warning: Invalid values in process %d, skipping\n", proc->id);
                    printf("  ID=%d, arrival=%d, runtime=%d, priority=%d, memsize=%d\n",
                           proc->id, proc->arrival, proc->runtime, proc->priority, proc->memsize);
                    continue;
                }
                
                // Initialize other fields
                proc->remaining_time = proc->runtime;
                proc->waiting_time = 0;
                proc->state = -1; // Not sent yet
                proc->pid = -1;
                proc->mem_address = -1; // Not allocated yet
                proc->start_time = -1;
                proc->finish_time = -1;
                proc->last_run_time = -1;
                proc->next = NULL;
                
                index++;
            } else {
                printf("Warning: Could not parse line (expected 5 fields): %s", line);
            }
        }
    }
    
    *count = index; // Update count to actual parsed processes
    fclose(file);
    printf("Read %d processes from input file\n", *count);
    
    // Print process details for verification
    for (int i = 0; i < *count; i++) {
        printf("Process %d: arrival=%d, runtime=%d, priority=%d, memsize=%d\n",
               (*processes)[i].id, (*processes)[i].arrival, (*processes)[i].runtime,
               (*processes)[i].priority, (*processes)[i].memsize);
    }
}

void clearResources(int signum)
{
    // Clear message queues
    int msgq_id = msgget(MSGKEY_PROC_GEN_SCHED, 0666);
    if (msgq_id != -1) {
        msgctl(msgq_id, IPC_RMID, NULL);
    }
    
    printf("\nProcess generator: Clearing resources...\n");
    exit(0);
}