#define main edgeops_application_main
#include "../../recipes-apps/edgeops-agent/files/src/main.cpp"
#undef main

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <unistd.h>

class TestCollector : public IMetricCollector {
public:
    SystemMetrics metrics;

    SystemMetrics collect() override {
        g_running = false;
        return metrics;
    }
};

class TestServiceController : public IServiceController {
public:
    std::string state = "inactive";

    std::string getServiceState(const std::string&) override {
        return state;
    }

    bool controlService(const std::string&,
                        const std::string&) override {
        return false;
    }

    std::vector<std::string> getRecentLogs(int = 25) override {
        return {};
    }
};

std::string temporaryPath(const std::string& name) {
    return "/tmp/edgeops_" + name + "_" +
           std::to_string(getpid());
}

void cleanDatabase(const std::string& path) {
    std::remove(path.c_str());
    std::remove((path + "-journal").c_str());
}

void testCustomConfiguration() {
    std::string path = temporaryPath("config") + ".conf";
    {
        std::ofstream file(path);
        file << "# Test configuration\n"
             << "port = 9090\n"
             << "cpu_threshold = 75.5\n"
             << "mem_threshold = 70\n"
             << "disk_threshold = 90\n"
             << "services = alpha.service, beta.service,,gamma.service\n"
             << "web_root = /tmp/test-web\n"
             << "db_path = /tmp/test-edgeops.db\n";
    }

    Config cfg = loadConfig(path);
    assert(cfg.port == 9090);
    assert(cfg.cpu_threshold == 75.5);
    assert(cfg.mem_threshold == 70);
    assert(cfg.disk_threshold == 90);
    assert(cfg.services.size() == 3);
    assert(cfg.services[0] == "alpha.service");
    assert(cfg.services[1] == "beta.service");
    assert(cfg.services[2] == "gamma.service");
    assert(cfg.web_root == "/tmp/test-web");
    assert(cfg.db_path == "/tmp/test-edgeops.db");

    std::remove(path.c_str());
}

void testMissingConfigurationUsesDefaults() {
    Config cfg = loadConfig("/tmp/edgeops_config_that_does_not_exist");
    assert(cfg.port == 8080);
    assert(cfg.cpu_threshold == 80.0);
    assert(cfg.mem_threshold == 80.0);
    assert(cfg.disk_threshold == 85.0);
    assert(cfg.services.size() == 2);
    assert(cfg.web_root == "/usr/share/edgeops/web");
}

void testMonitoringRaisesAlarmsAndSavesMetrics() {
    std::string path = temporaryPath("monitor");
    {
        Config cfg;
        cfg.db_path = path;
        cfg.cpu_threshold = 80;
        cfg.mem_threshold = 80;
        cfg.disk_threshold = 85;
        cfg.services = {"demo.service"};

        StorageManager storage;
        assert(storage.open(path));

        TestCollector collector;
        collector.metrics.cpu_pct = 95;
        collector.metrics.mem_used_pct = 90;
        collector.metrics.disks.push_back({"/data", 100, 5, 95});

        TestServiceController services;
        services.state = "inactive";

        g_running = true;
        monitorLoop(cfg, collector, services, storage);

        std::string alarms = storage.getAlarmsJson();
        assert(alarms.find("CPU usage is") != std::string::npos);
        assert(alarms.find("Memory usage is") != std::string::npos);
        assert(alarms.find("Storage usage is") != std::string::npos);
        assert(alarms.find("demo.service is inactive") != std::string::npos);

        std::string history = storage.getHistoryJson();
        assert(history.find("\"cpu_pct\":95") != std::string::npos);
    }
    cleanDatabase(path);
}

void testMonitoringResolvesRecoveredAlarms() {
    std::string path = temporaryPath("recovery");
    {
        Config cfg;
        cfg.db_path = path;
        cfg.cpu_threshold = 80;
        cfg.mem_threshold = 80;
        cfg.disk_threshold = 85;
        cfg.services = {"demo.service"};

        StorageManager storage;
        assert(storage.open(path));

        storage.raiseAlarm("CRITICAL", "cpu", "Old CPU alarm");
        storage.raiseAlarm("WARNING", "memory", "Old memory alarm");
        storage.raiseAlarm("CRITICAL", "storage", "Old disk alarm");
        storage.raiseAlarm("CRITICAL", "service:demo.service",
                           "Old service alarm");

        TestCollector collector;
        collector.metrics.cpu_pct = 20;
        collector.metrics.mem_used_pct = 30;
        collector.metrics.disks.push_back({"/data", 100, 90, 10});

        TestServiceController services;
        services.state = "active";

        g_running = true;
        monitorLoop(cfg, collector, services, storage);

        assert(storage.getAlarmsJson() == "{\"alarms\":[]}");
        std::string history = storage.getAlarmHistoryJson();
        assert(history.find("\"status\":\"recovered\"") !=
               std::string::npos);
    }
    cleanDatabase(path);
}


void testMonitoringWithoutDiskMetrics() {
    std::string path = temporaryPath("no_disk");
    {
        Config cfg;
        cfg.db_path = path;
        cfg.services = {"demo.service"};
        StorageManager storage;
        assert(storage.open(path));

        TestCollector collector;
        collector.metrics.cpu_pct = 10;
        collector.metrics.mem_used_pct = 10;

        TestServiceController services;
        services.state = "active";

        g_running = true;
        monitorLoop(cfg, collector, services, storage);

        assert(storage.getAlarmsJson().find("storage") ==
               std::string::npos);
        assert(storage.getHistoryJson().find("\"disk_pct\":0") !=
               std::string::npos);
    }
    cleanDatabase(path);
}

int main() {
    testCustomConfiguration();
    testMissingConfigurationUsesDefaults();
    testMonitoringRaisesAlarmsAndSavesMetrics();
    testMonitoringResolvesRecoveredAlarms();
    testMonitoringWithoutDiskMetrics();

    std::cout << "All 5 main and monitoring tests passed!\n";
    return 0;
}
