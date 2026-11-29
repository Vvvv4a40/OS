#include <algorithm>
#include <cerrno>
#include <charconv>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

class Socket {
public:
    explicit Socket(int fd = -1) : fd_(fd) {}
    ~Socket() { reset(); }

    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;

    int get() const { return fd_; }

    void reset(int fd = -1) {
        if (fd_ != -1) {
            close(fd_);
        }
        fd_ = fd;
    }

private:
    int fd_;
};

volatile std::sig_atomic_t hangupReceived = 0;
volatile std::sig_atomic_t stopRequested = 0;

void handleSignal(int signal) {
    if (signal == SIGHUP) {
        hangupReceived = 1;
    } else {
        stopRequested = 1;
    }
}

bool configureSignals(sigset_t& waitMask) {
    constexpr int watchedSignals[] = {SIGHUP, SIGINT, SIGTERM};
    sigset_t blocked;
    sigemptyset(&blocked);
    for (const int signal : watchedSignals) {
        sigaddset(&blocked, signal);
    }

    if (sigprocmask(SIG_BLOCK, &blocked, &waitMask) == -1) {
        std::perror("sigprocmask");
        return false;
    }

    struct sigaction action{};
    action.sa_handler = handleSignal;
    action.sa_mask = blocked;
    for (const int signal : watchedSignals) {
        sigdelset(&waitMask, signal);
        if (sigaction(signal, &action, nullptr) == -1) {
            std::perror("sigaction");
            return false;
        }
    }
    return true;
}

bool acceptClient(int listener, Socket& client) {
    const int fd = accept4(listener, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
    if (fd == -1) {
        if (errno == EAGAIN || errno == EINTR || errno == ECONNABORTED) {
            return true;
        }
        std::perror("accept4");
        return false;
    }

    if (client.get() != -1 || fd >= FD_SETSIZE) {
        close(fd);
        std::puts("New connection: rejected");
    } else {
        client.reset(fd);
        std::puts("New connection: accepted");
    }
    return true;
}

void readClient(Socket& client) {
    char buffer[4096];
    const auto received = recv(client.get(), buffer, sizeof(buffer), 0);
    if (received > 0) {
        std::printf("Received %zd bytes\n", received);
        return;
    }
    if (received < 0) {
        if (errno == EAGAIN || errno == EINTR) {
            return;
        }
        std::perror("recv");
    }
    client.reset();
    std::puts("Client disconnected");
}

int runServer(int listener, const sigset_t& waitMask) {
    Socket client;
    for (;;) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(listener, &readable);
        const int clientFd = client.get();
        if (clientFd != -1) {
            FD_SET(clientFd, &readable);
        }

        const int ready = pselect(std::max(listener, clientFd) + 1, &readable,
                                  nullptr, nullptr, nullptr, &waitMask);
        if (ready == -1 && errno != EINTR) {
            std::perror("pselect");
            return EXIT_FAILURE;
        }
        if (ready > 0) {
            // Linux can report ready sockets before delivering pending signals.
            const timespec noWait{};
            if (pselect(0, nullptr, nullptr, nullptr, &noWait, &waitMask) == -1 && errno != EINTR) {
                std::perror("pselect");
                return EXIT_FAILURE;
            }
        }

        if (hangupReceived) {
            hangupReceived = 0;
            std::puts("Received SIGHUP");
        }
        if (stopRequested) {
            return EXIT_SUCCESS;
        }
        if (ready <= 0) {
            continue;
        }

        if (clientFd != -1 && FD_ISSET(clientFd, &readable)) {
            readClient(client);
        }
        if (FD_ISSET(listener, &readable) && !acceptClient(listener, client)) {
            return EXIT_FAILURE;
        }
    }
}

bool parsePort(std::string_view text, unsigned int& port) {
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, port);
    return result.ec == std::errc{} && result.ptr == end && port <= 65535;
}

} // namespace

int main(int argc, char* argv[]) {
    unsigned int port = 8080;
    if (argc > 2 || (argc == 2 && !parsePort(argv[1], port))) {
        std::fprintf(stderr, "Usage: %s [port (0-65535)]\n", argv[0]);
        return EXIT_FAILURE;
    }

    sigset_t waitMask;
    if (!configureSignals(waitMask)) {
        return EXIT_FAILURE;
    }

    const Socket listener(socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0));
    if (listener.get() == -1) {
        std::perror("socket");
        return EXIT_FAILURE;
    }
    if (listener.get() >= FD_SETSIZE) {
        std::fputs("Listening socket descriptor exceeds the pselect limit\n", stderr);
        return EXIT_FAILURE;
    }

    const int reuse = 1;
    if (setsockopt(listener.get(), SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
        std::perror("setsockopt");
        return EXIT_FAILURE;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<in_port_t>(port));
    if (bind(listener.get(), reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == -1) {
        std::perror("bind");
        return EXIT_FAILURE;
    }
    if (listen(listener.get(), SOMAXCONN) == -1) {
        std::perror("listen");
        return EXIT_FAILURE;
    }

    socklen_t addressLength = sizeof(address);
    if (getsockname(listener.get(), reinterpret_cast<sockaddr*>(&address), &addressLength) == -1) {
        std::perror("getsockname");
        return EXIT_FAILURE;
    }
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::printf("Listening on 127.0.0.1:%u (PID %ld)\n",
                static_cast<unsigned int>(ntohs(address.sin_port)), static_cast<long>(getpid()));

    return runServer(listener.get(), waitMask);
}
