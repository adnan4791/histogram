#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <omp.h>
#include <papi.h>
#define N 100000000  // Size of the data array

static unsigned long get_thread_id(void) {
    return (unsigned long)pthread_self();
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

    if (argc != 2) {
        fprintf(stderr, "Usage: %s [0|1]\n", argv[0]);
        fprintf(stderr, " 0 = execute on little CPU\n");
        fprintf(stderr, " 1 = execute on big CPU\n");
        return 1;
    }

    mode = atoi(argv[1]);
    if (mode != 0 && mode != 1) {
        fprintf(stderr, "Argument must be 0 or 1\n");
        return 1;
    }

    if (PAPI_library_init(PAPI_VER_CURRENT) != PAPI_VER_CURRENT) {
        fprintf(stderr, "PAPI library init failed\n");
        return 1;
    }
    if (PAPI_thread_init(get_thread_id) != PAPI_OK) {
        fprintf(stderr, "PAPI thread init failed\n");
        return 1;
    }

    data = (int *)malloc(N * sizeof(int));
    Big_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    Little_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    // Initialize data
    for (i = 0; i < N; i++) {
        data[i] = rand() % 100;
    }

    // compute histogram in parallel without race condition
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

    long long papi_totals[2] = {0, 0};
    int papi_events[2] = {PAPI_L1_DCM, PAPI_L1_DCA};

    if (mode == 0) {
        // Execute on little CPU cores 0..3 and measure L1 cache miss ratio.
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(tid);

            int thread_eventset = PAPI_NULL;
            long long thread_counts[2] = {0, 0};
            int retval = PAPI_create_eventset(&thread_eventset);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI create event set failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }
            retval = PAPI_add_events(thread_eventset, papi_events, 2);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI add events failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }
            retval = PAPI_start(thread_eventset);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI start failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }

            #pragma omp for
            for (i = 0; i < N; i++) {
                Little_histogram[data[i]]++;
            }

            retval = PAPI_stop(thread_eventset, thread_counts);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI stop failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }

            #pragma omp critical
            {
                papi_totals[0] += thread_counts[0];
                papi_totals[1] += thread_counts[1];
            }

            PAPI_cleanup_eventset(thread_eventset);
            PAPI_destroy_eventset(&thread_eventset);
        }
    } else {
        // Execute on big CPU cores 4..7 and measure L1 cache miss ratio.
        #pragma omp parallel num_threads(4)
        {
            int tid = omp_get_thread_num();
            bind_thread_to_cpu(4 + tid);

            int thread_eventset = PAPI_NULL;
            long long thread_counts[2] = {0, 0};
            int retval = PAPI_create_eventset(&thread_eventset);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI create event set failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }
            retval = PAPI_add_events(thread_eventset, papi_events, 2);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI add events failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }
            retval = PAPI_start(thread_eventset);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI start failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }

            #pragma omp for
            for (i = 0; i < N; i++) {
                Big_histogram[data[i]]++;
            }

            retval = PAPI_stop(thread_eventset, thread_counts);
            if (retval != PAPI_OK) {
                fprintf(stderr, "PAPI stop failed: %s\n", PAPI_strerror(retval));
                exit(1);
            }

            #pragma omp critical
            {
                papi_totals[0] += thread_counts[0];
                papi_totals[1] += thread_counts[1];
            }

            PAPI_cleanup_eventset(thread_eventset);
            PAPI_destroy_eventset(&thread_eventset);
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
    if (papi_totals[1] > 0) {
        miss_ratio = (double)papi_totals[0] / (double)papi_totals[1];
    }

    printf("%d,%d,%.6f\n", lost_big, lost_little, miss_ratio);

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
