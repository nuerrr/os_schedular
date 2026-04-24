#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define NULL 0

struct processData_memory
{
    int arrivaltime;
    int priority;
    int runningtime;
    int memsize;  // NEW: Memory size field
    int id;
};

int main(int argc, char * argv[])
{
    FILE * pFile;
    
    // Open file for writing
    pFile = fopen("processes.txt", "w");
    if (!pFile) {
        printf("Error: Cannot create processes.txt\n");
        return 1;
    }
    
    int no;
    struct processData_memory pData;
    
    printf("Memory-enabled Test Process Generator\n");
    printf("=====================================\n");
    printf("Please enter the number of processes you want to generate: ");
    if (scanf("%d", &no) != 1 || no <= 0) {
        printf("Invalid number of processes. Must be positive integer.\n");
        fclose(pFile);
        return 1;
    }
    
    if (no > 50) {
        printf("Warning: Large number of processes (%d) may cause memory issues\n", no);
        printf("Memory limit is 1024 bytes total, max 256 bytes per process\n");
    }
    
    // Seed random number generator
    srand(time(NULL));
    
    // Write header comment
    fprintf(pFile, "#id\tarrival\truntime\tpriority\tmemsize\n");
    
    pData.arrivaltime = 1; // Start at time 1
    int total_memory = 0;
    
    printf("\nGenerating processes:\n");
    printf("ID\tArrival\tRuntime\tPriority\tMemSize\n");
    printf("--\t-------\t-------\t--------\t-------\n");
    
    for (int i = 1 ; i <= no ; i++)
    {
        // Generate data randomly with reasonable bounds
        pData.id = i;
        
        // Processes arrive with some spacing (0-5 time units apart for memory version)
        pData.arrivaltime += rand() % 6;
        
        // Runtime between 2-15 seconds (shorter for memory version)
        pData.runningtime = rand() % 14 + 2;
        
        // Priority between 0-10 (0=highest, 10=lowest)
        pData.priority = rand() % 11;
        
        // Memory size: power of 2 between 1-256 bytes for optimal buddy allocation
        int mem_powers[] = {1, 2, 4, 8, 16, 32, 64, 128, 256};
        int mem_choice = rand() % 9;
        pData.memsize = mem_powers[mem_choice];
        
        // Ensure we don't exceed total memory too early
        if (total_memory + pData.memsize > 1024 && i < no * 0.7) {
            // Use smaller memory size for early processes
            int small_powers[] = {1, 2, 4, 8, 16, 32};
            pData.memsize = small_powers[rand() % 6];
        }
        
        total_memory += pData.memsize;
        
        // Write in tab-separated format
        fprintf(pFile, "%d\t%d\t%d\t%d\t%d\n", 
                pData.id, pData.arrivaltime, pData.runningtime, 
                pData.priority, pData.memsize);
                
        // Display to user
        printf("%d\t%d\t%d\t%d\t\t%d\n",
               pData.id, pData.arrivaltime, pData.runningtime,
               pData.priority, pData.memsize);
    }
    
    fclose(pFile);
    
    printf("\n==========================================\n");
    printf("Successfully generated %d processes in processes.txt\n", no);
    printf("Arrival times range from 1 to approximately %d\n", pData.arrivaltime);
    printf("Total memory requested: %d bytes (limit: 1024 bytes)\n", total_memory);
    
    if (total_memory > 1024) {
        printf("WARNING: Total memory requested exceeds 1024 bytes!\n");
        printf("Some processes may be blocked waiting for memory.\n");
    } else {
        printf("Memory usage is within limits.\n");
    }
    
    printf("Memory allocation will use buddy system with power-of-2 blocks.\n");
    printf("==========================================\n");
    
    return 0;
}