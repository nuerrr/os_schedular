/* Test-case generator that ALWAYS emits 5-column lines
 * id  arrival  runtime  priority  memsize
 * Mem-sizes are powers of 2 in [1,256] so the buddy
 * allocator sees a good mix of blocks.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

struct ProcMem {
    int id, arrival, runtime, priority, memsize;
};

/* small helper so arrival times keep increasing */
static int next_arrival(int last)
{
    /* gap 0-5 ticks */
    return last + (rand() % 6);
}

static int pow2_choice(void)
{
    const int pow2[] = {1,2,4,8,16,32,64,128,256};
    return pow2[rand() % 9];
}

int main(void)
{
    FILE *out = fopen("processes.txt","w");
    if (!out) { perror("processes.txt"); return 1; }

    int n;
    printf("How many processes to generate? ");
    if (scanf("%d",&n)!=1 || n<=0) { puts("Positive integer only"); return 1; }

    /* optional heavy-memory mode */
    char heavy = 'n';
    printf("Heavy memory (try to exceed 1 KB)? [y/N] ");
    getchar();               /* eat '\n' */
    heavy = getchar();
    srand((unsigned)time(NULL));

    fprintf(out,"#id arrival runtime priority memsize\n");

    int arrival = 0, total_mem = 0;
    for (int i=1;i<=n;++i) {
        struct ProcMem p;
        p.id        = i;
        arrival     = next_arrival(arrival);
        p.arrival   = arrival;
        p.runtime   = rand()%30 + 1;        /* 1–30 ticks  */
        p.priority  = rand()%11;            /* 0–10        */
        p.memsize   = pow2_choice();        /* 1–256 bytes */

        if (heavy=='y' || heavy=='Y')
            /* 50 % chance to bump mem to 512 or 1024 to force blocking */
            if (rand()%2) p.memsize <<= (rand()%2 + 1); /* ×2 or ×4 */

        total_mem += p.memsize;
        fprintf(out,"%d %d %d %d %d\n",
                p.id, p.arrival, p.runtime, p.priority, p.memsize);
    }
    fclose(out);

    printf("\nGenerated %d processes in processes.txt\n", n);
    printf("Total memory requested: %d bytes\n", total_mem);
    puts("File format: id arrival runtime priority memsize (5 columns)");
    return 0;
}
