#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace {
constexpr std::size_t max_request_size = 1024 * 1024;
constexpr std::size_t max_arguments = 1024;
constexpr unsigned int max_clients = 64;

std::unordered_map<std::string, std::string> values;
std::mutex values_mutex;
std::atomic<unsigned int> client_count{0};

enum class ParseResult { complete, incomplete, invalid };

ParseResult parse_number(const std::string& input, std::size_t& pos, char prefix,
                         std::size_t limit, std::size_t& number) {
    if (pos == input.size()) return ParseResult::incomplete;
    if (input[pos++] != prefix) return ParseResult::invalid;
    const auto end = input.find("\r\n", pos);
    if (end == std::string::npos) return ParseResult::incomplete;
    if (end == pos) return ParseResult::invalid;
    number = 0;
    for (; pos < end; ++pos) {
        const char c = input[pos];
        if (c < '0' || c > '9') return ParseResult::invalid;
        const auto digit = static_cast<std::size_t>(c - '0');
        if (digit > limit || number > (limit - digit) / 10) return ParseResult::invalid;
        number = number * 10 + digit;
    }
    pos += 2;
    return ParseResult::complete;
}

ParseResult parse_request(const std::string& input, std::size_t& consumed,
                          std::vector<std::string>& args) {
    std::size_t pos = 0;
    std::size_t count = 0;
    auto result = parse_number(input, pos, '*', max_arguments, count);
    if (result != ParseResult::complete) return result;
    if (count == 0) return ParseResult::invalid;

    for (std::size_t i = 0; i < count; ++i) {
        std::size_t length = 0;
        result = parse_number(input, pos, '$', max_request_size, length);
        if (result != ParseResult::complete) return result;
        if (length > input.size() - pos || input.size() - pos - length < 2)
            return ParseResult::incomplete;
        if (input.compare(pos + length, 2, "\r\n") != 0) return ParseResult::invalid;
        args.emplace_back(input.data() + pos, length);
        pos += length + 2;
        if (pos > max_request_size) return ParseResult::invalid;
    }
    consumed = pos;
    return ParseResult::complete;
}

std::string bulk(const std::string& value) {
    return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
}

std::string execute(const std::vector<std::string>& args, bool& close_connection) {
    std::string command = args[0];
    std::transform(command.begin(), command.end(), command.begin(), [](unsigned char c) {
        return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : static_cast<char>(c);
    });

    if (command == "PING") {
        if (args.size() == 1) return "+PONG\r\n";
        if (args.size() == 2) return bulk(args[1]);
    } else if (command == "ECHO") {
        if (args.size() == 2) return bulk(args[1]);
    } else if (command == "QUIT") {
        if (args.size() == 1) {
            close_connection = true;
            return "+OK\r\n";
        }
    } else if (command == "SET") {
        if (args.size() == 3) {
            std::lock_guard<std::mutex> lock(values_mutex);
            values[args[1]] = args[2];
            return "+OK\r\n";
        }
    } else if (command == "GET") {
        if (args.size() == 2) {
            std::lock_guard<std::mutex> lock(values_mutex);
            const auto it = values.find(args[1]);
            return it == values.end() ? "$-1\r\n" : bulk(it->second);
        }
    } else if (command == "DEL") {
        if (args.size() >= 2) {
            std::lock_guard<std::mutex> lock(values_mutex);
            std::size_t removed = 0;
            for (std::size_t i = 1; i < args.size(); ++i) removed += values.erase(args[i]);
            return ":" + std::to_string(removed) + "\r\n";
        }
    } else {
        return "-ERR unknown command\r\n";
    }
    return "-ERR wrong number of arguments\r\n";
}

bool send_all(int fd, const std::string& response) {
    std::size_t sent = 0;
    while (sent < response.size()) {
        const auto n = send(fd, response.data() + sent, response.size() - sent, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

void serve_client(int fd) {
    std::string input;
    char buffer[4096];
    bool done = false;
    while (!done) {
        const auto n = recv(fd, buffer, sizeof(buffer), 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        input.append(buffer, static_cast<std::size_t>(n));
        while (!input.empty()) {
            std::size_t consumed = 0;
            std::vector<std::string> args;
            const auto result = parse_request(input, consumed, args);
            if (result == ParseResult::invalid ||
                (result == ParseResult::incomplete && input.size() > max_request_size)) {
                send_all(fd, "-ERR protocol error\r\n");
                done = true;
                break;
            }
            if (result == ParseResult::incomplete) break;
            bool close_connection = false;
            const auto response = execute(args, close_connection);
            input.erase(0, consumed);
            if (!send_all(fd, response) || close_connection) {
                done = true;
                break;
            }
        }
    }
    close(fd);
    --client_count;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 2) {
        std::cerr << "Usage: mini-redis [port]\n";
        return 1;
    }
    long port = 6379;
    if (argc == 2) {
        char* end = nullptr;
        errno = 0;
        port = std::strtol(argv[1], &end, 10);
        if (errno || end == argv[1] || *end != '\0' || port < 1 || port > 65535) {
            std::cerr << "Invalid port\n";
            return 1;
        }
    }
    std::signal(SIGPIPE, SIG_IGN);
    const int server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0) {
        std::perror("socket");
        return 1;
    }
    int reuse = 1;
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (bind(server, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0 ||
        listen(server, SOMAXCONN) < 0) {
        std::perror("server");
        close(server);
        return 1;
    }
    std::cout << "Listening on 127.0.0.1:" << port << std::endl;
    while (true) {
        const int client = accept(server, nullptr, nullptr);
        if (client < 0) {
            if (errno == EINTR) continue;
            std::perror("accept");
            break;
        }
        if (client_count >= max_clients) {
            close(client);
            continue;
        }
        ++client_count;
        try {
            std::thread(serve_client, client).detach();
        } catch (const std::system_error&) {
            --client_count;
            close(client);
        }
    }
    close(server);
    return 1;
}
