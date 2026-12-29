#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <chrono>
#include <thread>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include<unistd.h>
#include <cstdio>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "usage: oe_client <csv file>\n";
        return 1;
    }

    std::ifstream file(argv[1]);

    if (!file.is_open()) {
        std::cerr << "cannot open " << argv[1] << "\n";
        return 1;
    }

    // AF_NET: IPv4, SOCK_STREAM: TCP
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET; // IPv4
    addr.sin_port = htons(14300); // port on which slipstream waits (14300). htons for conversion to little endian format
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr); // 127.0.0.1 means local host, same machine. It sets the ip address of same machine to addr.sin_addr

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) < 0) {
        perror("connect");
        return 1;
    }

    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);


    std::string line;
    bool header_seen = false;
    bool started = false;
    std::chrono::steady_clock::time_point start;
    long long first_ms = 0;

    while (std::getline(file, line)) {
        if (line.empty()) continue;
        if (line.starts_with('#')) continue;
        if (!header_seen) {
            header_seen = true;
            continue;
        }
        std::istringstream row(line);
        std::string field;
        std::vector<std::string> fields;
        while (std::getline(row, field, ',')) {
            fields.push_back(field);
        }
        if (fields.size() < 3 || fields[2]!="SYNTH1") continue;

        long long h = std::stoll(fields[0].substr(0, 2));
        long long m = std::stoll(fields[0].substr(3, 2));
        long long s = std::stoll(fields[0].substr(6, 2));
        long long ms = std::stoll(fields[0].substr(9, 3));

        long long row_ms = h*3600000 + m*60000 + s*1000 + ms;

        if (!started) {
            start = std::chrono::steady_clock::now();
            first_ms = row_ms;
            started = true;
        }

        std::this_thread::sleep_until(start+std::chrono::milliseconds(row_ms - first_ms));
        std::cout << line << std::endl;
    }
    return 0;
}
