#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <csignal>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace std;

struct Route {
    string prefix;
    string host;
    int port;
};

const vector<Route> ROUTES = {
    {"/a", "127.0.0.1", 9001},
    {"/b", "127.0.0.1", 9002},
    {"/c", "127.0.0.1", 9003},
};

int connectToBackend(const Route& route) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(route.port);
    inet_pton(AF_INET, route.host.c_str(), &address.sin_addr);

    if (connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

bool sendAll(int fd, const string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

bool receiveMore(int fd, string& into) {
    char buffer[4096];
    ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
    if (n <= 0) return false;
    into.append(buffer, n);
    return true;
}

string makeResponse(const string& status) {
    string body = status + "\n";
    return "HTTP/1.1 " + status + "\r\n"
           "Content-Type: text/plain\r\n"
           "Content-Length: " + to_string(body.size()) + "\r\n"
           "Connection: close\r\n"
           "\r\n" +
           body;
}

const Route* findRoute(const string& dest) {
    string p = dest.substr(0, dest.find('?'));
    for (const Route& route : ROUTES) {
        if (p == route.prefix || p.rfind(route.prefix + "/", 0) == 0) return &route;
    }
    return nullptr;
}

void forward(int client, const string& dest, const Route& route) {
    int backend = connectToBackend(route);
    if (backend < 0) {
        sendAll(client, makeResponse("502 Bad Gateway"));
        return;
    }

    sendAll(backend,
        "GET " + dest + " HTTP/1.1\r\n"
        "Host: " + route.host + ":" + to_string(route.port) + "\r\n"
        "Connection: close\r\n"
        "\r\n");

    string chunk;
    while (receiveMore(backend, chunk)) {
        if (!sendAll(client, chunk)) break;
        chunk.clear();
    }
    close(backend);
}

void Hcl(int client) {
    string data;
    while (data.find("\r\n\r\n") == string::npos) {
        if (!receiveMore(client, data)) {
            close(client);
            return;
        }
    }

    string method, dest;
    istringstream(data) >> method >> dest;
    cout << dest + "\n" << flush;

    const Route* route = findRoute(dest);
    if (route) forward(client, dest, *route);
    else sendAll(client, makeResponse("404 Not Found"));
    close(client);
}

int main() {
    signal(SIGPIPE, SIG_IGN);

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
