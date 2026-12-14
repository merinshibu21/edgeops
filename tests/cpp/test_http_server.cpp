#include "http_server.hpp"
#include <arpa/inet.h>
#include <cassert>
#include <cstdio>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

class MockCollector : public IMetricCollector {
public:
    SystemMetrics collect() override {
        SystemMetrics m;
        m.uptime_sec = 3600;
        m.cpu_pct = 45.5;
        m.mem_total_kb = 8000;
        m.mem_avail_kb = 3000;
        m.mem_used_pct = 62.5;
        m.disks.push_back({"/", 1000, 400, 60.0});
        m.network.push_back({"eth0", "up", 1200, 800});
        return m;
    }
};
class MockServiceController : public IServiceController {
public:
    std::string getServiceState(const std::string& unit) override {
        return unit == "demo.service" ? "active" : "inactive";
    }

    bool controlService(const std::string& unit,
                        const std::string& action) override {
        lastUnit = unit;
        lastAction = action;
        return unit == "demo.service" &&
               (action == "start" || action == "stop");
    }

    std::vector<std::string> getRecentLogs(int lines = 25) override {
        lastLogLimit = lines;
        return {"Service started", "CPU usage normal"};
    }
    std::string lastUnit;
    std::string lastAction;
    int lastLogLimit = 0;
};
std::thread serverThread;

int startServer(HttpServer& server, std::atomic<bool>& running,
                int port) {
    running = true;
    serverThread = std::thread([&server, &running]() {
        server.serve(running);
    });

    int client = socket(AF_INET, SOCK_STREAM, 0);
    assert(client >= 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    for (int attempt = 0; attempt < 50; ++attempt) {
        if (connect(client, reinterpret_cast<sockaddr*>(&addr),
                    sizeof(addr)) == 0) {
            return client;
        }
        usleep(20000);
    }
    close(client);
    assert(false && "HTTP server did not start");
    return -1;
}
std::string request(HttpServer& server, std::atomic<bool>& running,
                    int port, const std::string& method,
                    const std::string& path) {
    int client = startServer(server, running, port);
    std::string req = method + " " + path +
                      " HTTP/1.1\r\nHost: localhost\r\n\r\n";

    assert(send(client, req.data(), req.size(), 0) ==
           static_cast<ssize_t>(req.size()));

    std::string response;
    char buffer[2048];
    ssize_t n;
    while ((n = recv(client, buffer, sizeof(buffer), 0)) > 0) {
        response.append(buffer, static_cast<size_t>(n));
    }
    close(client);
    running = false;
    if (serverThread.joinable()) serverThread.join();
    return response;
}
void testVersionEndpoint() {
    Config cfg;
    cfg.port = 18081;
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "GET", "/api/version");
    assert(response.find("HTTP/1.1 200 OK") != std::string::npos);
    assert(response.find("\"version\":\"1.0\"") != std::string::npos);
}
void testStatusEndpoint() {
    Config cfg;
    cfg.port = 18082;
    cfg.services = {"demo.service"};
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "GET", "/api/status");
    assert(response.find("HTTP/1.1 200 OK") != std::string::npos);
    assert(response.find("\"cpu_pct\":45.5") != std::string::npos);
    assert(response.find("\"total_kb\":8000") != std::string::npos);
    assert(response.find("\"mount\":\"/\"") != std::string::npos);
    assert(response.find("\"iface\":\"eth0\"") != std::string::npos);
    assert(response.find("\"name\":\"demo.service\"") != std::string::npos);
    assert(response.find("\"state\":\"active\"") != std::string::npos);
}
void testLogsEndpoint() {
    Config cfg;
    cfg.port = 18083;
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "GET", "/api/logs");
    assert(response.find("HTTP/1.1 200 OK") != std::string::npos);
    assert(response.find("Service started") != std::string::npos);
    assert(response.find("CPU usage normal") != std::string::npos);
    assert(services.lastLogLimit == 25);
}
void testUnknownRoute() {
    Config cfg;
    cfg.port = 18084;
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "GET", "/invalid");
    assert(response.find("HTTP/1.1 404 Not Found") != std::string::npos);
    assert(response.find("\"error\":\"not found\"") != std::string::npos);
}
void testServiceControl() {
    Config cfg;
    cfg.port = 18085;
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "POST", "/api/services/demo.service/start");
    assert(response.find("HTTP/1.1 200 OK") != std::string::npos);
    assert(services.lastUnit == "demo.service");
    assert(services.lastAction == "start");
    assert(response.find("\"state\":\"active\"") != std::string::npos);
}
void testRejectedServiceControl() {
    Config cfg;
    cfg.port = 18086;
    MockCollector collector;
    MockServiceController services;
    StorageManager storage;
    HttpServer server(cfg, collector, services, storage);
    std::atomic<bool> running{false};

    std::string response = request(server, running, cfg.port,
                                   "POST", "/api/services/demo.service/restart");
    assert(response.find("HTTP/1.1 400 Bad Request") != std::string::npos);
}
int main() {
    testVersionEndpoint();
    testStatusEndpoint();
    testLogsEndpoint();
    testUnknownRoute();
    testServiceControl();
    testRejectedServiceControl();

    std::cout << "All 6 HTTP server tests passed!\n";
    return 0;
}