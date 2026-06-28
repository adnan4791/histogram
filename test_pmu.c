#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <linux/perf_event.h>

// Fungsi untuk membaca ID tipe PMU dinamis dari kernel
int dapatkan_tipe_pmu() {
    FILE *f = fopen("/sys/bus/event_source/devices/armv8_pmuv3/type", "r");
    if (!f) {
        return PERF_TYPE_HARDWARE; // Fallback ke standar jika gagal
    }
    int tipe = 0;
    if (fscanf(f, "%d", &tipe) != 1) {
        tipe = PERF_TYPE_HARDWARE;
    }
    fclose(f);
    return tipe;
}

long perf_event_open(struct perf_event_attr *hw_event, pid_t pid,
                     int cpu, int group_fd, unsigned long flags) {
    return syscall(__NR_perf_event_open, hw_event, pid, cpu, group_fd, flags);
}

int main() {
    struct perf_event_attr pe;
    long long count_instr = 0;
    long long count_cycles = 0;
    int fd_instr, fd_cycles;

    // Ambil tipe PMU dinamis untuk ARMv8 PMU di Orange Pi 5
    int tipe_pmu = dapatkan_tipe_pmu();
    printf("Mendeteksi ID PMU ARMv8: %d\n", tipe_pmu);

    // --- Konfigurasi INSTRUCTIONS ---
    __builtin_memset(&pe, 0, sizeof(struct perf_event_attr));
    pe.type = tipe_pmu; // Paksa gunakan PMU hardware ARMv8 yang terdeteksi
    pe.size = sizeof(struct perf_event_attr);
    pe.config = PERF_COUNT_HW_INSTRUCTIONS;
    pe.disabled = 1;
    pe.exclude_kernel = 1;
    pe.exclude_hv = 1;

    // Ikat ke core saat ini (proses ini sendiri), di core mana pun (-1)
    fd_instr = perf_event_open(&pe, 0, -1, -1, 0);
    if (fd_instr == -1) { 
        perror("Gagal membuka counter instruksi"); 
        exit(1); 
    }

    // --- Konfigurasi CYCLES ---
    pe.config = PERF_COUNT_HW_CPU_CYCLES;
    fd_cycles = perf_event_open(&pe, 0, -1, -1, 0);
    if (fd_cycles == -1) { 
        perror("Gagal membuka counter cycles"); 
        exit(1); 
    }

    // Mulai hitung
    ioctl(fd_instr, PERF_EVENT_IOC_RESET, 0);
    ioctl(fd_instr, PERF_EVENT_IOC_ENABLE, 0);
    ioctl(fd_cycles, PERF_EVENT_IOC_RESET, 0);
    ioctl(fd_cycles, PERF_EVENT_IOC_ENABLE, 0);

    // =======================================================
    // BEBAN KERJA YANG INGIN DIUKUR (Contoh: Loop)
    // =======================================================
    printf("Mengeksekusi loop kalkulasi...\n");
    for(volatile int i = 0; i < 50000000; i++); 
    // =======================================================

    // Berhenti hitung
    ioctl(fd_instr, PERF_EVENT_IOC_DISABLE, 0);
    ioctl(fd_cycles, PERF_EVENT_IOC_DISABLE, 0);

    // Baca hasil dari register hardware
    read(fd_instr, &count_instr, sizeof(long long));
    read(fd_cycles, &count_cycles, sizeof(long long));

    printf("\n=== HASIL PENGUKURAN HARDWARE ===\n");
    printf("Jumlah Instruksi : %lld\n", count_instr);
    printf("Jumlah CPU Cycles: %lld\n", count_cycles);
    if (count_cycles > 0) {
        printf("IPC (Instructions Per Cycle): %.2f\n", (double)count_instr / count_cycles);
    }

    close(fd_instr);
    close(fd_cycles);
    return 0;
}

