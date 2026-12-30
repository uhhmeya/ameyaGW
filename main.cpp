#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <csignal>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <cstdint>

using namespace std;


unordered_map<string, tuple<int, int, mutex*>> rt = {
    {"/a", {9001, -1, new mutex}},
    {"/b", {9002, -1, new mutex}},
    {"/c", {9003, -1, new mutex}},
};

bool send(int fd, const string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

string get_res(int backend) {
    string res;
    char buffer[4096];
    size_t total = string::npos;
    while (res.size() < total) {
        ssize_t n = recv(backend, buffer, sizeof(buffer), 0);
        if (n <= 0) break;
        res.append(buffer, n);
        size_t end = res.find("\r\n\r\n");
        if (end != string::npos)
            total = end + 4 + stoi(res.substr(res.find("Content-Length: ") + 16));
    }
    return res;
}

string get_dest(int client) {
    uint32_t length = 0;
    if (recv(client, &length, 4, MSG_WAITALL) != 4) return "dc";
    length = ntohl(length);
    string req(length, '\0');
    if (recv(client, req.data(), length, MSG_WAITALL) != length) return "dc";
    string method, dest;
    istringstream(req) >> method >> dest;
    return dest;
}

void Hcl(int cl) {
    while (true) {
        string d = get_dest(cl);
        if (d == "dc") break;

        auto& [port, fd, lock] = rt.at(d);
        lock->lock();
        send(fd, "GET " + d + " HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
        string res = get_res(fd);
        lock->unlock();

        uint32_t L = htonl(res.size());
        send(cl, string(reinterpret_cast<char*>(&L), 4) + res);
    }
    close(cl);
}

int main() {
    signal(SIGPIPE, SIG_IGN);

    for (auto& [d, row] : rt) {
        auto& [port, handler, lock] = row;
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in service{};
        service.sin_family = AF_INET;
        service.sin_port = htons(port);
        inet_pton(AF_INET, "127.0.0.1", &service.sin_addr);
        connect(fd, reinterpret_cast<sockaddr*>(&service), sizeof(service));
        handler = fd;
    }

    int port = 8080;
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    ::bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    listen(listener, SOMAXCONN);

    while (true) {
        int cl = accept(listener, nullptr, nullptr);
        thread(Hcl, cl).detach();
    }
}
