#!bin/bash
echo performance > /sys/devices/system/cpu/cpufreq/policy4/scaling_governor
echo 1800000 > /sys/devices/system/cpu/cpufreq/policy4/scaling_max_freq # BIG to 1.8GHz
echo 1800000 > /sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq # LITTLE stays 1.8GHz


