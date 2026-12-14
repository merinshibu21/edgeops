#include "storage.hpp"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <string>
#include <unistd.h>

std::string dbPath(const std::string& name) {
    return "/tmp/edgeops_" + name + "_" +
           std::to_string(getpid()) + ".db";
}

void cleanDb(const std::string& path) {
    std::remove(path.c_str());
    std::remove((path + "-journal").c_str());
}

int occurrences(const std::string& text, const std::string& key) {
    int count = 0;
    size_t pos = 0;
    while ((pos = text.find(key, pos)) != std::string::npos) {
        ++count;
        pos += key.size();
    }
    return count;
}

void testDatabaseCreation() {
    std::string path = dbPath("create");
    {
        StorageManager db;
        assert(db.open(path));
        assert(db.getHistoryJson() == "{\"samples\":[]}");
        assert(db.getAlarmsJson() == "{\"alarms\":[]}");
    }
    cleanDb(path);
}

void testSaveAndRetrieve() {
    std::string path = dbPath("save");
    {
        StorageManager db;
        assert(db.open(path));
        db.saveSample("1.0", 45.5, 60.0, 30.0);
        std::string result = db.getHistoryJson();
        assert(result.find("\"version\":\"1.0\"") != std::string::npos);
        assert(result.find("\"cpu_pct\":45.5") != std::string::npos);
        assert(result.find("\"mem_pct\":60") != std::string::npos);
        assert(result.find("\"disk_pct\":30") != std::string::npos);
    }
    cleanDb(path);
}

void testHistoryLimit() {
    std::string path = dbPath("limit");
    {
        StorageManager db;
        assert(db.open(path));
        db.saveSample("v1", 10, 20, 30);
        db.saveSample("v2", 40, 50, 60);
        db.saveSample("v3", 70, 80, 90);
        std::string result = db.getHistoryJson(2);
        assert(occurrences(result, "\"version\":") == 2);
        assert(result.find("\"version\":\"v3\"") != std::string::npos);
        assert(result.find("\"version\":\"v1\"") == std::string::npos);
    }
    cleanDb(path);
}

void testJsonEscaping() {
    std::string path = dbPath("escape");
    {
        StorageManager db;
        assert(db.open(path));
        db.saveSample("release\"one", 10, 20, 30);
        std::string result = db.getHistoryJson();
        assert(result.find("release\\\"one") != std::string::npos);
    }
    cleanDb(path);
}

void testDuplicateActiveAlarm() {
    std::string path = dbPath("duplicate");
    {
        StorageManager db;
        assert(db.open(path));
        db.raiseAlarm("warning", "cpu", "High CPU");
        db.raiseAlarm("critical", "cpu", "CPU still high");
        std::string result = db.getAlarmsJson();
        assert(occurrences(result, "\"id\":") == 1);
        assert(result.find("High CPU") != std::string::npos);
    }
    cleanDb(path);
}

void testAlarmRecoveryAndReraise() {
    std::string path = dbPath("recovery");
    {
        StorageManager db;
        assert(db.open(path));
        db.raiseAlarm("warning", "memory", "High memory");
        db.resolveAlarm("memory");

        std::string history = db.getAlarmHistoryJson();
        assert(history.find("\"status\":\"recovered\"") != std::string::npos);
        assert(history.find("\"recovered_ts\":null") == std::string::npos);

        db.raiseAlarm("warning", "memory", "High memory again");
        std::string active = db.getAlarmsJson();
        assert(active.find("High memory again") != std::string::npos);
        assert(occurrences(active, "\"id\":") == 1);
    }
    cleanDb(path);
}

void testUnopenedDatabase() {
    StorageManager db;
    db.saveSample("1.0", 10, 20, 30);
    db.raiseAlarm("warning", "cpu", "Test");
    db.resolveAlarm("cpu");
    assert(db.getHistoryJson() == "{\"samples\":[]}");
    assert(db.getAlarmsJson() == "{\"alarms\":[]}");
    assert(db.getAlarmHistoryJson() == "{\"alarms\":[]}");
}


void testZeroHistoryLimit() {
    std::string path = dbPath("zero_limit");
    {
        StorageManager db;
        assert(db.open(path));
        db.saveSample("v1", 10, 20, 30);
        assert(db.getHistoryJson(0) == "{\"samples\":[]}");
    }
    cleanDb(path);
}

void testDatabaseReopenPersistence() {
    std::string path = dbPath("reopen");
    {
        StorageManager db;
        assert(db.open(path));
        db.saveSample("1.1", 25, 35, 45);
        db.raiseAlarm("WARNING", "cpu", "Persisted alarm");
    }
    {
        StorageManager db;
        assert(db.open(path));
        assert(db.getHistoryJson().find("\"version\":\"1.1\"") !=
               std::string::npos);
        assert(db.getAlarmsJson().find("Persisted alarm") !=
               std::string::npos);
    }
    cleanDb(path);
}


void testIndependentAlarmRecovery() {
    std::string path = dbPath("independent_alarms");
    {
        StorageManager db;
        assert(db.open(path));
        db.raiseAlarm("WARNING", "cpu", "CPU alarm");
        db.raiseAlarm("CRITICAL", "memory", "Memory alarm");
        db.resolveAlarm("cpu");

        std::string alarms = db.getAlarmsJson();
        assert(alarms.find("CPU alarm") == std::string::npos);
        assert(alarms.find("Memory alarm") != std::string::npos);
    }
    cleanDb(path);
}

int main() {
    testDatabaseCreation();
    testSaveAndRetrieve();
    testHistoryLimit();
    testZeroHistoryLimit();
    testDatabaseReopenPersistence();
    testIndependentAlarmRecovery();
    testJsonEscaping();
    testDuplicateActiveAlarm();
    testAlarmRecoveryAndReraise();
    testUnopenedDatabase();

    std::cout << "All 10 storage tests passed!\n";
    return 0;
}
