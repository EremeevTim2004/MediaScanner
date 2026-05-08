#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <set>
#include <map>
#include <algorithm>
#include <filesystem>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

namespace fs = std::filesystem;

// Расширения по категориям
const std::set<std::string> IMAGE_EXTS = {".jpg", ".jpeg", ".png", ".gif", ".bmp", ".tiff", ".webp"};
const std::set<std::string> AUDIO_EXTS = {".mp3", ".wav", ".ogg", ".flac", ".aac", ".wma"};
const std::set<std::string> VIDEO_EXTS = {".mpg", ".mpeg", ".mp4", ".avi", ".mkv", ".mov", ".webm"};

// Глобальные данные для HTTP-режима
std::string g_json;
std::mutex g_mutex;
std::atomic<bool> g_running{true};

// Приведение к нижнему регистру
static std::string to_lower(const std::string &s) {
    std::string low = s;
    std::transform(low.begin(), low.end(), low.begin(), ::tolower);
    return low;
}

// Проверка категории
static std::string category(const std::string &ext_lower) {
    if (IMAGE_EXTS.count(ext_lower)) return "images";
    if (AUDIO_EXTS.count(ext_lower)) return "audio";
    if (VIDEO_EXTS.count(ext_lower)) return "video";
    return "";
}

// Сбор мультимедиа в JSON-строку
std::string scan_directory(const std::string &root) {
    std::map<std::string, std::vector<std::string>> groups = {
        {"audio", {}}, {"video", {}}, {"images", {}}
    };

    if (!fs::exists(root) || !fs::is_directory(root))
        return "{}";

    try {
        for (const auto &entry : fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = to_lower(entry.path().extension().string());
            std::string cat = category(ext);
            if (cat.empty()) continue;
            groups[cat].push_back(entry.path().filename().string());
        }
    } catch (const std::exception &e) {
        std::cerr << "Scan error: " << e.what() << std::endl;
    }

    // Сборка JSON вручную
    std::string json = "{";
    bool first_cat = true;
    for (const auto &[cat, files] : groups) {
        if (!first_cat) json += ", ";
        first_cat = false;
        json += "\"" + cat + "\": [";
        bool first_file = true;
        for (const auto &f : files) {
            if (!first_file) json += ", ";
            first_file = false;
            json += "\"" + f + "\"";
        }
        json += "]";
    }
    json += "}";
    return json;
}

// Запись JSON в файл
void write_json_file(const std::string &path, const std::string &json) {
    std::ofstream ofs(path, std::ios::trunc);
    if (ofs) ofs << json;
    // ошибки игнорируем, чтобы не уронить всё приложение
}

// Поток периодического сканирования (для HTTP-режима)
void scanner_thread(const std::string &root, unsigned int interval_sec) {
    while (g_running) {
        std::string json = scan_directory(root);
        {
            std::lock_guard<std::mutex> lock(g_mutex);
            g_json = json;
        }
        std::this_thread::sleep_for(std::chrono::seconds(interval_sec));
    }
}

// Простейший HTTP-сервер (один клиент за раз)
void run_http_server(unsigned short port) {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        std::cerr << "Failed to create socket\n";
        return;
    }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);
    if (bind(server_fd, (sockaddr*)&addr, sizeof(addr)) < 0) {
        std::cerr << "Bind failed\n";
        close(server_fd);
        return;
    }
    if (listen(server_fd, 5) < 0) {
        std::cerr << "Listen failed\n";
        close(server_fd);
        return;
    }

    std::cout << "HTTP server listening on port " << port << std::endl;
    while (g_running) {
        int client = accept(server_fd, nullptr, nullptr);
        if (client < 0) continue;

        // Читаем запрос (упрощённо)
        char buf[4096] = {0};
        ssize_t n = recv(client, buf, sizeof(buf)-1, 0);
        if (n <= 0) { close(client); continue; }
        std::string request(buf, n);

        // Ответ 404 по умолчанию
        std::string response_body = "Not Found";
        std::string status = "404 Not Found";
        std::string content_type = "text/plain";

        // Проверяем GET /media_files
        if (request.find("GET /media_files ") != std::string::npos ||
            request.find("GET /media_files\r\n") != std::string::npos ||
            request.find("GET /media_files HTTP") != std::string::npos) {

            std::lock_guard<std::mutex> lock(g_mutex);
            response_body = g_json;
            status = "200 OK";
            content_type = "application/json";
        }

        std::string http_response =
            "HTTP/1.1 " + status + "\r\n"
            "Content-Type: " + content_type + "\r\n"
            "Content-Length: " + std::to_string(response_body.size()) + "\r\n"
            "Connection: close\r\n"
            "\r\n" +
            response_body;

        send(client, http_response.data(), http_response.size(), 0);
        close(client);
    }
    close(server_fd);
}

void signal_handler(int) {
    g_running = false;
}

int main(int argc, char *argv[]) {
    // Значения по умолчанию
    std::string root_dir;
    unsigned int interval_sec = 10;
    bool http_mode = false;

    // Чтение аргументов
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--http") {
            http_mode = true;
        } else if (arg == "--interval" && i + 1 < argc) {
            interval_sec = std::stoul(argv[++i]);
        } else if (arg == "--path" && i + 1 < argc) {
            root_dir = argv[++i];
        } else {
            std::cerr << "Usage: " << argv[0] << " [--http] [--interval SEC] [--path DIR]\n";
            return 1;
        }
    }

    // Домашний каталог по умолчанию
    if (root_dir.empty()) {
        const char *home = getenv("HOME");
        if (!home) {
            std::cerr << "HOME not set, specify --path\n";
            return 1;
        }
        root_dir = home;
    }

    // Обработка сигнала для чистого завершения в HTTP-режиме
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    if (http_mode) {
        // Запускаем сканирующий поток
        std::thread scanner(scanner_thread, root_dir, interval_sec);
        scanner.detach();

        // Запускаем HTTP-сервер (блокирует main до SIGINT)
        run_http_server(1234);
    } else {
        // Запись в файл
        std::string out_file = std::string(getenv("HOME")) + "/.media_files";
        while (g_running) {
            std::string json = scan_directory(root_dir);
            write_json_file(out_file, json);
            std::this_thread::sleep_for(std::chrono::seconds(interval_sec));
        }
    }

    return 0;
}