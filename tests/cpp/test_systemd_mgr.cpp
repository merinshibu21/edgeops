#include "systemd_mgr.hpp"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static std::string mockDir;

void writeMock(const std::string& name, const std::string& content) {
    std::string path = mockDir + "/" + name;
    std::ofstream file(path);
    file << content;
    file.close();
    assert(chmod(path.c_str(), 0755) == 0);
}

void setupMocks() {
    char path[] = "/tmp/edgeops_mock_XXXXXX";
    char* dir = mkdtemp(path);
    assert(dir != nullptr);
    mockDir = dir;

    writeMock("systemctl",
        "#!/bin/sh\n"
        "if [ \"$1\" = \"is-active\" ]; then\n"
        "  printf '%s' \"$MOCK_SYSTEMCTL_STATE\"\n"
        "  exit 0\n"
        "fi\n"
        "exit \"${MOCK_SYSTEMCTL_EXIT:-0}\"\n");

    writeMock("journalctl",
        "#!/bin/sh\n"
        "printf '%s' \"$MOCK_JOURNAL_OUTPUT\"\n"
        "exit \"${MOCK_JOURNAL_EXIT:-0}\"\n");

    const char* oldPath = std::getenv("PATH");
    std::string newPath = mockDir + ":" + (oldPath ? oldPath : "");
    assert(setenv("PATH", newPath.c_str(), 1) == 0);
}

void testValidUnitNames() {
    assert(SystemdManager::isSafeUnitName("edgeops-agent"));
    assert(SystemdManager::isSafeUnitName("demo.service"));
    assert(SystemdManager::isSafeUnitName("my_service"));
    assert(SystemdManager::isSafeUnitName("worker@1.service"));
}

void testInvalidUnitNames() {
    assert(!SystemdManager::isSafeUnitName(""));
    assert(!SystemdManager::isSafeUnitName(std::string(65, 'a')));
    assert(!SystemdManager::isSafeUnitName("bad service"));
    assert(!SystemdManager::isSafeUnitName("bad/service"));
    assert(!SystemdManager::isSafeUnitName("bad;name"));
    assert(!SystemdManager::isSafeUnitName("bad$name"));
    assert(!SystemdManager::isSafeUnitName("bad&name"));
}

void testUnitNameLengthBoundary() {
    assert(SystemdManager::isSafeUnitName(std::string(64, 'a')));
    assert(!SystemdManager::isSafeUnitName(std::string(65, 'a')));
}

void testInvalidRequestsRejected() {
    SystemdManager manager;
    assert(manager.getServiceState("bad;name") == "invalid");
    assert(manager.getServiceState("") == "invalid");
    assert(!manager.controlService("bad;name", "start"));
    assert(!manager.controlService("", "stop"));
    assert(!manager.controlService("demo.service", "delete"));
    assert(!manager.controlService("demo.service", "enable"));
    assert(!manager.controlService("demo.service", ""));
}

void testActiveServiceState() {
    setenv("MOCK_SYSTEMCTL_STATE", "active \r\n", 1);
    SystemdManager manager;
    assert(manager.getServiceState("demo.service") == "active");
}

void testInactiveServiceState() {
    setenv("MOCK_SYSTEMCTL_STATE", "inactive\n", 1);
    SystemdManager manager;
    assert(manager.getServiceState("demo.service") == "inactive");
}

void testUnknownServiceState() {
    setenv("MOCK_SYSTEMCTL_STATE", "", 1);
    SystemdManager manager;
    assert(manager.getServiceState("demo.service") == "unknown");
}

void testSuccessfulServiceControls() {
    setenv("MOCK_SYSTEMCTL_EXIT", "0", 1);
    SystemdManager manager;
    assert(manager.controlService("demo.service", "start"));
    assert(manager.controlService("demo.service", "stop"));
    assert(manager.controlService("demo.service", "restart"));
}

void testFailedServiceControl() {
    setenv("MOCK_SYSTEMCTL_EXIT", "1", 1);
    SystemdManager manager;
    assert(!manager.controlService("demo.service", "restart"));
}


void testCommandNotFoundExitStatus() {
    setenv("MOCK_SYSTEMCTL_EXIT", "127", 1);
    SystemdManager manager;
    assert(!manager.controlService("demo.service", "restart"));
    setenv("MOCK_SYSTEMCTL_EXIT", "0", 1);
}

void testRecentLogs() {
    setenv("MOCK_JOURNAL_OUTPUT", "first log\n\nsecond log\n", 1);
    SystemdManager manager;
    auto logs = manager.getRecentLogs(25);
    assert(logs.size() == 2);
    assert(logs[0] == "first log");
    assert(logs[1] == "second log");
}

void testEmptyLogs() {
    setenv("MOCK_JOURNAL_OUTPUT", "", 1);
    SystemdManager manager;
    assert(manager.getRecentLogs(25).empty());
}

void testInvalidLogLimits() {
    SystemdManager manager;
    assert(manager.getRecentLogs(0).empty());
    assert(manager.getRecentLogs(-1).empty());
}

void cleanupMocks() {
    unlink((mockDir + "/systemctl").c_str());
    unlink((mockDir + "/journalctl").c_str());
    rmdir(mockDir.c_str());
}

int main() {
    setupMocks();

    testValidUnitNames();
    testInvalidUnitNames();
    testUnitNameLengthBoundary();
    testInvalidRequestsRejected();
    testActiveServiceState();
    testInactiveServiceState();
    testUnknownServiceState();
    testSuccessfulServiceControls();
    testFailedServiceControl();
    testCommandNotFoundExitStatus();
    testRecentLogs();
    testEmptyLogs();
    testInvalidLogLimits();

    cleanupMocks();
    std::cout << "All 13 systemd manager tests passed!\n";
    return 0;
}
