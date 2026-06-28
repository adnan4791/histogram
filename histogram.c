#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sched.h>
#include <omp.h>
#define N 1000000  // Size of the data array

static void bind_thread_to_cpu(int cpu_id) {
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(cpu_id, &cpuset);

    if (pthread_setaffinity_np(pthread_self(), sizeof(cpuset), &cpuset) != 0) {
        perror("pthread_setaffinity_np");
    }
}

/* histogram computation with OpenMP using omp critical*/
int main() {
    int *data, *Big_histogram, *Little_histogram, *histogram;
    int i, j;
    int num_threads = omp_get_max_threads();

    data = (int *)malloc(N * sizeof(int));
    Big_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    Little_histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    histogram = (int *)calloc(100, sizeof(int)); // Assuming 100 bins for histogram
    // Initialize data
    for (i = 0; i < N; i++) {
        data[i] = rand() % 100;
    }

    // compute histogram in parallel without race condition
    

    // Bind the first parallel region to CPUs 0..3
    #pragma omp parallel num_threads(4)
    {
        int tid = omp_get_thread_num();
        bind_thread_to_cpu(tid);

        #pragma omp for
        for (i = 0; i < N; i++) {
            Little_histogram[data[i]]++;
        }
    }

    // Bind the second parallel region to CPUs 4..7
    #pragma omp parallel num_threads(4)
    {
        int tid = omp_get_thread_num();
        bind_thread_to_cpu(4+tid);

        #pragma omp for
        for (i = 0; i < N; i++) {
            Big_histogram[data[i]]++;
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
    printf("%d,", lost_big);
    printf("%d\n", lost_little);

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
