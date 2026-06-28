#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <pthread.h>
#include <sched.h>
#include <omp.h>
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <string.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <arm_neon.h>
#define N 10000000  // Size of the data array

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

static void accumulate_histogram_neon(const uint8_t *data, int start, int end, int local_histogram[100]) {
    int i;
    for (i = start; i + 15 < end; i += 16) {
        uint8x16_t v = vld1q_u8(data + i);
        uint8_t tmp[16];
        vst1q_u8(tmp, v);
        for (int k = 0; k < 16; k++) {
            local_histogram[tmp[k]]++;
        }
    }
    for (; i < end; i++) {
        local_histogram[data[i]]++;
    }
}

int main(int argc, char *argv[]) {
    uint8_t *data;
    int *Big_histogram, *Little_histogram, *histogram;
    int i;
    int mode;
    const char *CSV_FILENAME = "histogram_simd.csv";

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

    data = (uint8_t *)malloc(N * sizeof(uint8_t));
    Big_histogram = (int *)calloc(100, sizeof(int));
    Little_histogram = (int *)calloc(100, sizeof(int));
    histogram = (int *)calloc(100, sizeof(int));
    if (!data || !Big_histogram || !Little_histogram || !histogram) {
        perror("malloc");
        return 1;
    }

    for (i = 0; i < N; i++) {
        data[i] = (uint8_t)(rand() % 100);
    }

    long long perf_totals[2] = {0, 0};

    if (mode == 0) {
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(tid);

            struct perf_event_attr pe;
            int fd_miss = -1, fd_ref = -1;
            long long counts[2] = {0, 0};
            int local_histogram[100] = {0};

            memset(&pe, 0, sizeof(struct perf_event_attr));
            pe.type = PERF_TYPE_HARDWARE;
            pe.size = sizeof(struct perf_event_attr);
            pe.config = event_a;
            pe.disabled = 1;
            pe.exclude_kernel = 1;
            pe.exclude_hv = 1;

            fd_miss = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_miss < 0) perror("perf_event_open miss");

            pe.config = event_b;
            fd_ref = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_ref < 0) perror("perf_event_open ref");

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_RESET, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_RESET, 0);
            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_ENABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_ENABLE, 0);

            #pragma omp for schedule(static)
            for (i = 0; i < N; i += 16) {
                int end = i + 16;
                if (end > N) end = N;
                accumulate_histogram_neon(data, i, end, local_histogram);
            }

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_DISABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_DISABLE, 0);

            if (fd_miss >= 0) read(fd_miss, &counts[0], sizeof(long long));
            if (fd_ref >= 0) read(fd_ref, &counts[1], sizeof(long long));

            //#pragma omp critical
            for (int k = 0; k < 100; k++) {
                    Little_histogram[k] += local_histogram[k];
                }
            #pragma omp critical
            {
                perf_totals[0] += counts[0];
                perf_totals[1] += counts[1];
            }

            if (fd_miss >= 0) close(fd_miss);
            if (fd_ref >= 0) close(fd_ref);
        }
    } else {
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(4 + tid);

            struct perf_event_attr pe;
            int fd_miss = -1, fd_ref = -1;
            long long counts[2] = {0, 0};
            int local_histogram[100] = {0};

            memset(&pe, 0, sizeof(struct perf_event_attr));
            pe.type = PERF_TYPE_HARDWARE;
            pe.size = sizeof(struct perf_event_attr);
            pe.config = event_a;
            pe.disabled = 1;
            pe.exclude_kernel = 1;
            pe.exclude_hv = 1;

            fd_miss = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_miss < 0) perror("perf_event_open miss");

            pe.config = event_b;
            fd_ref = perf_event_open(&pe, 0, -1, -1, 0);
            if (fd_ref < 0) perror("perf_event_open ref");

            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_RESET, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_RESET, 0);
            if (fd_miss >= 0) ioctl(fd_miss, PERF_EVENT_IOC_ENABLE, 0);
            if (fd_ref >= 0) ioctl(fd_ref, PERF_EVENT_IOC_ENABLE, 0);

            #pragma omp for schedule(static)
            for (i = 0; i < N; i += 16) {
                int end = i + 16;
                if (end > N) end = N;
                accumulate_histogram_neon(data, i, end, local_histogram);
            }
            for (int k = 0; k < 100; k++) {
                    Big_histogram[k] += local_histogram[k];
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

        #pragma omp for schedule(static)
        for (i = 0; i < N; i += 16) {
            int end = i + 16;
            if (end > N) end = N;
            accumulate_histogram_neon(data, i, end, local_histogram);
        }

        #pragma omp critical
        {
            for (int k = 0; k < 100; k++) {
                histogram[k] += local_histogram[k];
            }
        }
    }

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
                fprintf(f, "mode,event,target_lost,measured\n");
            }
            fprintf(f, "%d,%s,%d,%.6f\n", mode, event_name, target_lost, miss_ratio);
            fclose(f);
        } else {
            perror("fopen CSV");
        }
    }

    free(data);
    free(Big_histogram);
    free(Little_histogram);
    free(histogram);
    return 0;
}
