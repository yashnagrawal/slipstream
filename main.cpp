#include <iostream>
#include <string>
#include <arpa/inet.h> // htons inet_pton()
#include <sys/socket.h> // socket(), bind(), listen(), accept()
#include <netinet/in.h> // sockadddr_in
#include <unistd.h> // close()
#include <poll.h>
#include <vector>
#include <cstdint>
#include <csignal>

int main(int argc, char* argv[]) {
    // if slipstream sends to a client that is gone, os will not kill slipstream with signal
    signal(SIGPIPE, SIG_IGN);

    std::string symbol;
    int max_quantity;
    float participation_cap;
    int vwap_window_ms;
    float band_bps;
    std::string md_host;
    int md_port;
    std::string oe_host;
    int oe_port;
    std::string transport;

    if (argc < 2) {
        std::cerr << "invalid usage";
        return 1;
    }

    for (int i=1; i<argc; i++) {
        std::string_view arg = argv[i];

        if (arg == "--symbol") {
            symbol = argv[++i];
        }
        else  if (arg == "--max-quantity") {
            max_quantity = std::stoi(argv[++i]);
        }
        else if (arg == "--participation-cap") {
            participation_cap = std::stof(argv[++i]);
        }
        else if (arg == "--vwap-window-ms") {
            vwap_window_ms = std::stoi(argv[++i]);
        }
        else if (arg == "--band-bps") {
            band_bps = std::stof(argv[++i]);
        }
        else if (arg == "--md-host") {
            md_host = argv[++i];
        }
        else if (arg == "--md-port") {
            md_port = std::stoi(argv[++i]);
        }
        else if (arg == "--oe-host") {
            oe_host = argv[++i];
        }
        else if (arg == "--oe-port") {
            oe_port = std::stoi(argv[++i]);
        }
        else if (arg == "--transport") {
            transport = argv[++i];
        }
        else {
            std::cerr << "Unknown or incomplete argument" << arg << "\n";
            return 1;
        }
    }

    int md_listen = socket(AF_INET, SOCK_STREAM, 0);
    if (md_listen == -1) {
        std::cerr << "md socket:" << std::strerror(errno) << "\n";
        return 1;
    }

    int yes = 1;
    setsockopt(md_listen, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    sockaddr_in md_addr{};
    md_addr.sin_family = AF_INET;
    md_addr.sin_port = htons(md_port);
    // this program waits on the md_host ip address over TCP
    if (inet_pton(AF_INET, md_host.c_str(), &md_addr.sin_addr) != 1) { // this program waits on the md_host ip address over TCP
        std::cerr << "bad --md-host " << md_host << "\n";
        return 1;
    }

    // ensures only this program listens to port 14200 and returns error if other program already does
    if (bind(md_listen, (sockaddr*)&md_addr, sizeof md_addr) == 1) {
        std::cerr << "md bind: " << std::strerror(errno);
        return 1;
    }

    if (listen(md_listen, 1) == -1) {
        std::cerr << "listen: " << std::strerror(errno);
        return 1;
    }

    // oe client
    int oe_listen = socket(AF_INET, SOCK_STREAM, 0);
    if (oe_listen == -1) {
        std::cerr << "oe socket:" << std::strerror(errno) << "\n";
        return 1;
    }
    yes = 1;
    setsockopt(oe_listen, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    sockaddr_in oe_addr{};
    oe_addr.sin_family = AF_INET;
    oe_addr.sin_port = htons(oe_port);
    // this program waits on the oe_host ip address over TCP
    if (inet_pton(AF_INET, oe_host.c_str(), &oe_addr.sin_addr) != 1) { // this program waits on the oe_host ip address over TCP
        std::cerr << "bad --oe-host " << oe_host << "\n";
        return 1;
    }

    // ensures only this program listens to port 14200 and returns error if other program already does
    if (bind(oe_listen, (sockaddr*)&oe_addr, sizeof oe_addr) == 1) {
        std::cerr << "oe bind: " << std::strerror(errno);
        return 1;
    }

    if (listen(oe_listen, 1) == -1) {
        std::cerr << "listen: " << std::strerror(errno);
        return 1;
    }

    // waits until md client is connected and every byte comes with md_fd
    int md_fd = accept(md_listen, nullptr, nullptr);
    if (md_fd == -1) {
        std::cerr << "md accept: " << std::strerror(errno);
        return 1;
    }
    std::cout << "MD connected \n";

    // waits until oe client is connected and every byte comes with oe_fd
    int oe_fd = accept(oe_listen, nullptr, nullptr);
    if (oe_fd == -1) {
        std::cerr << "oe accept: " << std::strerror(errno);
        return 1;
    }
    std::cout << "OE connected \n";

    // closes only the listening sockets, fds are still open
    close(md_listen);
    close(oe_listen);

    pollfd fds[2] = {{md_fd, POLLIN, 0}, {oe_fd, POLLIN, 0}};
    std::vector<std::uint8_t> md_leftover;
    std::vector<std::uint8_t> oe_leftover;
    bool running = true;

    while (running) {
        // wait until atleast once client has sent bytes, 2: how many entries, -1: no time limit
        int ready = poll(fds, 2, -1);
        if (ready == -1) {
            if (errno == EINTR) { // signal interrupted poll
                continue;
            }
            std::cerr << "poll: " << std::strerror(errno) << "\n";
            return 1;
        }

        for (pollfd& entry:fds) {
            if (entry.revents != 0) {
                std::uint8_t buf[4096];
                ssize_t got = recv(entry.fd, buf, sizeof buf, 0);
                if (got > 0) {
                    if (entry.fd == md_fd) {
                        md_leftover.insert(md_leftover.end(), buf, buf+got);
                    }
                    else if (entry.fd == oe_fd) {
                        oe_leftover.insert(oe_leftover.end(), buf, buf+got);
                    }
                }
                else if (got == 0 && errno == EINTR) {
                    continue;
                }
                else if (got == -1) {
                    std::cerr << "rec: " << std::strerror(errno) << "\n";
                }
                if (got == 0 || got == -1) {
                    int other = entry.fd == md_fd ? oe_fd : md_fd;
                    shutdown(other, SHUT_RDWR);
                    close(md_fd);
                    close(oe_fd);
                    running = false;
                    break;
                }
            }
        }
    }

    std::cout << "execution report goes here \n";
    return 0;
}
