#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <csignal>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>


constexpr int PORT = 8080;

int createListeningSocket(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port);

    if (bind(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0) {
        perror("bind");
        close(fd);
        return -1;
    }
    if (listen(fd, 16) < 0) {
        perror("listen");
        close(fd);
        return -1;
    }
    return fd;
}

std::string readRequest(int client) {
    std::string request;
    char buffer[1024];

    while (request.find("\r\n\r\n") == std::string::npos && request.size() < 8192) {
        ssize_t n = recv(client, buffer, sizeof(buffer), 0);
        if (n <= 0) break;
        request.append(buffer, n);
    }
    return request;
}

std::string makeResponse(const std::string& status, const std::string& body) {
    return "HTTP/1.1 " + status + "\r\n"
           "Content-Type: text/plain\r\n"
           "Content-Length: " + std::to_string(body.size()) + "\r\n"
           "Connection: close\r\n"
           "\r\n" +
           body;
}

void sendAll(int client, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        ssize_t n = send(client, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return;
        sent += n;
    }
}

void handleClient(int client) {
    std::string request = readRequest(client);

    std::istringstream firstLine(request.substr(0, request.find("\r\n")));
    std::string method, path, version;

    if (!(firstLine >> method >> path >> version)) {
        sendAll(client, makeResponse("400 Bad Request", "Bad request\n"));
        return;
    }

    std::cout << method << " " << path << std::endl;

    std::string body = "Hello from ameyaGW! You asked for " + method + " " + path + "\n";
    sendAll(client, makeResponse("200 OK", body));
}

int main() {
    std::signal(SIGPIPE, SIG_IGN);

    int server = createListeningSocket(PORT);
    if (server < 0) return 1;

    std::cout << "Listening on http://localhost:" << PORT << std::endl;

    while (true) {
        int client = accept(server, nullptr, nullptr);
        if (client < 0) { perror("accept"); continue; }

        timeval timeout{};
        timeout.tv_sec = 5;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

        handleClient(client);
        close(client);
    }
}
