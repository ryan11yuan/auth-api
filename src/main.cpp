#include <httplib.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>

#include <exception>
#include <iostream>
#include <thread>

#include "api.hpp"
#include "config.hpp"
#include "supabase_auth_client.hpp"

namespace {

int run() {
    // Ctrl+C / docker stop: blocked in every thread, then received by the one
    // that waits for them below.
    sigset_t stop_signals;
    sigemptyset(&stop_signals);
    sigaddset(&stop_signals, SIGINT);
    sigaddset(&stop_signals, SIGTERM);

    const Config config = load_config(".env");
    const SupabaseAuthClient auth(config.supabase_url, config.supabase_key);

    if (const AuthResult health = auth.health(); !health.ok()) {
        std::cerr << "Cannot connect to Supabase at " << config.supabase_url << ": " << health.error
                  << "\nCheck SUPABASE_URL and SUPABASE_KEY, and that the project is not paused.\n";
        return 1;
    }

    httplib::Server server;
    register_routes(server, auth);
    // cpp-httplib's default, SO_REUSEPORT, would let a second copy of the
    // server silently share the port. SO_REUSEADDR only allows quick restarts.
    server.set_socket_options([](socket_t sock) {
        const int yes = 1;
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    });

    if (!server.bind_to_port(config.host, config.port)) {
        std::cerr << "Cannot listen on " << config.host << ":" << config.port << " (is the port in use?)\n";
        return 1;
    }

    pthread_sigmask(SIG_BLOCK, &stop_signals, nullptr);
    std::thread([&server, stop_signals] {
        int signal = 0;
        sigwait(&stop_signals, &signal);
        server.wait_until_ready();
        server.stop();
    }).detach();

    std::cout << "Server running and connected to Supabase" << std::endl;
    return server.listen_after_bind() ? 0 : 1;
}

}  // namespace

int main() {
    try {
        return run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
