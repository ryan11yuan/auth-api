#pragma once

#include <httplib.h>

#include <thread>

// Runs an httplib::Server on a free local port for the lifetime of the object.
// Register the routes on `server`, then call start().
class TestServer {
public:
    ~TestServer() {
        server.stop();
        if (thread_.joinable()) thread_.join();
    }

    void start() {
        port_ = server.bind_to_any_port("127.0.0.1");
        thread_ = std::thread([this] { server.listen_after_bind(); });
        server.wait_until_ready();
    }

    int port() const { return port_; }
    std::string url() const { return "http://127.0.0.1:" + std::to_string(port_); }

    httplib::Server server;

private:
    int port_ = 0;
    std::thread thread_;
};
