#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <omp.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>#include <arm_neon.h>#define N 1000000  // Size of the data array

static long
perf_event_open(struct perf_event_attr *hw_event, pid_t pid,
                int cpu, int group_fd, unsigned long flags)
{
    return syscall(__NR_perf_event_open, hw_event, pid, cpu, group_fd, flags);
}

static void bind_thread_to_cpu(int cpu_id) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);

    if (pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset) != 0) {
        perror("pthread_setaffinity_np");
    }
}

/* histogram computation with OpenMP using omp critical*/
int main(int argc, char *argv[]) {
    int *data, *Big_histogram, *Little_histogram, *histogram;
    int i, j;
    int mode;
    const char *CSV_FILENAME = "histogram_results.csv";

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s [0|1] [event]\n", argv[0]);
        fprintf(stderr, " 0 = execute on little CPU\n");
        fprintf(stderr, " 1 = execute on big CPU\n");
        fprintf(stderr, " event (optional): cache (default) | instr\n");
        return 1;
    }

    mode = atoi(argv[1]);
    if (mode != 0 && mode != 1) {
        fprintf(stderr, "Argument must be 0 or 1\n");
        return 1;
    }

    const char *event_name = "cache";
    if (argc == 3) event_name = argv[2];
    int event_a = PERF_COUNT_HW_CACHE_MISSES;
    int event_b = PERF_COUNT_HW_CACHE_REFERENCES;
    if (strcmp(event_name, "instr") == 0) {
        event_a = PERF_COUNT_HW_INSTRUCTIONS;
        event_b = PERF_COUNT_HW_CPU_CYCLES;
    }

    /* No external library init required when using perf_event_open */

    data = (int *)malloc(N * sizeof(int));
    Big_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    Little_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    // Initialize data
    for (i = 0; i < N; i++) {
        data[i] = rand() % 100;
    }

    // compute histogram in parallel without race condition
    

    long long perf_totals[2] = {0, 0};

    if (mode == 0) {
        // Execute on little CPU cores 0..3 and measure L1 cache miss ratio.
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(tid);

            struct perf_event_attr pe;
            int fd_miss = -1, fd_ref = -1;
            long long counts[2] = {0, 0};

            memset(&pe, 0, sizeof(struct perf_event_attr));
            pe.type = PERF_TYPE_HARDWARE;
            pe.size = sizeof(struct perf_event_attr);
            pe.config = event_a;
            pe.disabled = 1;
            pe.exclude_kernel = 1;
            pe.exclude_hv = 1;

            fd_miss = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_miss < 0) {
                perror("perf_event_open miss");
            }

            pe.config = event_b;
            fd_ref = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_ref < 0) {
                perror("perf_event_open ref");
            }

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_RESET, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_RESET, 0);
            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_ENABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_ENABLE, 0);

            #pragma omp for
            for (i = 0; i < N; i++) {
                Little_histogram[data[i]]++;
            }

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_DISABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_DISABLE, 0);

            if (fd_miss >= 0) read(fd_miss, &counts[0], sizeof(long long));
            if (fd_ref >= 0) read(fd_ref, &counts[1], sizeof(long long));

            #pragma omp critical
            {
                perf_totals[0] += counts[0];
                perf_totals[1] += counts[1];
            }

            if (fd_miss >= 0) close(fd_miss);
            if (fd_ref >= 0) close(fd_ref);
        }
    } else {
        // Execute on big CPU cores 4..7 and measure L1 cache miss ratio.
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(4 + tid);

            struct perf_event_attr pe;
            int fd_miss = -1, fd_ref = -1;
            long long counts[2] = {0, 0};

            memset(&pe, 0, sizeof(struct perf_event_attr));
            pe.type = PERF_TYPE_HARDWARE;
            pe.size = sizeof(struct perf_event_attr);
            pe.config = event_a;
            pe.disabled = 1;
            pe.exclude_kernel = 1;
            pe.exclude_hv = 1;

            fd_miss = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_miss < 0) {
                perror("perf_event_open miss");
            }

            pe.config = event_b;
            fd_ref = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_ref < 0) {
                perror("perf_event_open ref");
            }

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_RESET, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_RESET, 0);
            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_ENABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_ENABLE, 0);

            #pragma omp for
            for (i = 0; i < N; i++) {
                Big_histogram[data[i]]++;
            }

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_DISABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_DISABLE, 0);

            if (fd_miss >= 0) read(fd_miss, &counts[0], sizeof(long long));
            if (fd_ref >= 0) read(fd_ref, &counts[1], sizeof(long long));

            #pragma omp critical
            {
                perf_totals[0] += counts[0];
                perf_totals[1] += counts[1];
            }

            if (fd_miss >= 0) close(fd_miss);
            if (fd_ref >= 0) close(fd_ref);
        }
    }
    #pragma omp parallel
    {
        int local_histogram[100] = {0};

        #pragma omp for nowait
        for (i = 0; i < N; i++) {
            local_histogram[data[i]]++;
        }

        #pragma omp critical
        {
            for (int j = 0; j < 100; j++) {
                histogram[j] += local_histogram[j];
            }
        }
    }
    // compute and print lost update for Big_cpu and Little_cpu
    int total_big = 0;
    int total_little = 0;
    int reference_total = 0;
    for (i = 0; i < 100; i++) {
        total_big += Big_histogram[i];
        total_little += Little_histogram[i];
        reference_total += histogram[i];
    }
    int lost_big = reference_total - total_big;
    int lost_little = reference_total - total_little;

    double miss_ratio = 0.0;
    if (perf_totals[1] > 0) {
        miss_ratio = (double)perf_totals[0] / (double)perf_totals[1];
    }

    int target_lost = (mode == 0) ? lost_little : lost_big;
    printf("%d,%.6f\n", target_lost, miss_ratio);

    /* Append results to CSV */
    {
        FILE *f = fopen(CSV_FILENAME, "r");
        int need_header = 0;
        if (!f) {
            need_header = 1;
        } else {
            fclose(f);
        }

        f = fopen(CSV_FILENAME, "a");
        if (f) {
            if (need_header) {
                fprintf(f, "mode,event,target_lost,miss_ratio\n");
            }
            fprintf(f, "%d,%s,%d,%.6f\n", mode, event_name, target_lost, miss_ratio);
            fclose(f);
        } else {
            perror("fopen CSV");
        }
    }

    // Print histogram
   /*
    for (i = 0; i < 100; i++) {
        printf("Bin %d: %d\n", i, histogram[i]);
    }*/

    free(data);
    free(Big_histogram);
    free(Little_histogram);
    free(histogram);
    return 0;
}
