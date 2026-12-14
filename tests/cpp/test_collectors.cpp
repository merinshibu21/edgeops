
#include "collectors.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

void test_cpu_normal_usage() {
    unsigned long long prevIdle = 0;
    unsigned long long prevTotal = 0;

    double result = LinuxTelemetryCollector::parseCpuStat(
        "cpu 50 0 0 50 0 0 0 0 0",
        prevIdle, prevTotal
    );

    assert(std::abs(result - 50.0) < 0.01);
}

void test_cpu_full_usage() {
    unsigned long long prevIdle = 0;
    unsigned long long prevTotal = 0;

    double result = LinuxTelemetryCollector::parseCpuStat(
        "cpu 100 0 0 0 0 0 0 0 0",
        prevIdle, prevTotal
    );

    assert(std::abs(result - 100.0) < 0.01);
}

void test_cpu_zero_usage() {
    unsigned long long prevIdle = 0;
    unsigned long long prevTotal = 0;

    double result = LinuxTelemetryCollector::parseCpuStat(
        "cpu 0 0 0 100 0 0 0 0 0",
        prevIdle, prevTotal
    );

    assert(std::abs(result) < 0.01);
}

void test_cpu_no_change() {
    unsigned long long prevIdle = 50;
    unsigned long long prevTotal = 100;

    double result = LinuxTelemetryCollector::parseCpuStat(
        "cpu 50 0 0 50 0 0 0 0 0",
        prevIdle, prevTotal
    );

    assert(result == 0.0);
}

void test_cpu_invalid_input() {
    unsigned long long prevIdle = 0;
    unsigned long long prevTotal = 0;

    double result = LinuxTelemetryCollector::parseCpuStat(
        "invalid input", prevIdle, prevTotal
    );

    assert(result == 0.0);
    assert(prevIdle == 0);
    assert(prevTotal == 0);
}

void test_memory_normal_usage() {
    unsigned long total = 0;
    unsigned long available = 0;
    double used = 0.0;

    LinuxTelemetryCollector::parseMemInfo(
        "MemTotal: 1000 kB\nMemAvailable: 250 kB\n",
        total, available, used
    );

    assert(total == 1000);
    assert(available == 250);
    assert(std::abs(used - 75.0) < 0.01);
}

void test_memory_full_usage() {
    unsigned long total = 0;
    unsigned long available = 0;
    double used = 0.0;

    LinuxTelemetryCollector::parseMemInfo(
        "MemTotal: 1000 kB\nMemAvailable: 0 kB\n",
        total, available, used
    );

    assert(std::abs(used - 100.0) < 0.01);
}

void test_memory_zero_usage() {
    unsigned long total = 0;
    unsigned long available = 0;
    double used = 0.0;

    LinuxTelemetryCollector::parseMemInfo(
        "MemTotal: 1000 kB\nMemAvailable: 1000 kB\n",
        total, available, used
    );

    assert(std::abs(used) < 0.01);
}

void test_memory_empty_input() {
    unsigned long total = 500;
    unsigned long available = 300;
    double used = 50.0;

    LinuxTelemetryCollector::parseMemInfo(
        "", total, available, used
    );

    assert(total == 0);
    assert(available == 0);
    assert(used == 0.0);
}

void test_memory_available_exceeds_total() {
    unsigned long total = 0;
    unsigned long available = 0;
    double used = 0.0;

    LinuxTelemetryCollector::parseMemInfo(
        "MemTotal: 1000 kB\nMemAvailable: 1200 kB\n",
        total, available, used
    );

    assert(std::abs(used) < 0.01);
}

void test_collector_construction() {
    LinuxTelemetryCollector collector;
}

void test_collect_system_metrics() {
    LinuxTelemetryCollector collector;
    SystemMetrics metrics = collector.collect();

    assert(metrics.uptime_sec > 0.0);
    assert(metrics.mem_total_kb > 0);
    assert(metrics.mem_avail_kb > 0);
    assert(metrics.mem_used_pct >= 0.0);
    assert(metrics.mem_used_pct <= 100.0);
}

void test_collect_disk_information() {
    LinuxTelemetryCollector collector;
    SystemMetrics metrics = collector.collect();

    assert(!metrics.disks.empty());

    const DiskStats& rootDisk = metrics.disks[0];

    assert(rootDisk.mount == "/");
    assert(rootDisk.total_mb > 0);
    assert(rootDisk.used_pct >= 0.0);
    assert(rootDisk.used_pct <= 100.0);
}

void test_collect_network_information() {
    LinuxTelemetryCollector collector;
    SystemMetrics metrics = collector.collect();

    assert(!metrics.network.empty());

    for (const NetStats& net : metrics.network) {
        assert(!net.iface.empty());
        assert(!net.operstate.empty());
    }
}

int main() {
    test_cpu_normal_usage();
    test_cpu_full_usage();
    test_cpu_zero_usage();
    test_cpu_no_change();
    test_cpu_invalid_input();

    test_memory_normal_usage();
    test_memory_full_usage();
    test_memory_zero_usage();
    test_memory_empty_input();
    test_memory_available_exceeds_total();

    test_collector_construction();
    test_collect_system_metrics();
    test_collect_disk_information();
    test_collect_network_information();
    std::cout << "All 14 C++ collector tests passed!\n";
    return 0;
}
