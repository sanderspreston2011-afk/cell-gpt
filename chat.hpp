#pragma once
#include <curl/curl.h>
#include <nlohmann/json.hpp>
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>
#include <cctype>
#include <cstdio>
#include <netinet/in.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <unistd.h>

namespace chat {
using json = nlohmann::json;
enum State { NEEDS_INSTALL, LOADING, READY, FAILED };
struct Msg { std::string role, text; bool hidden; std::string thought; };

inline std::atomic<State> state{NEEDS_INSTALL};
inline std::atomic<bool> busy{false}, stop{false}, thinking{false}, cancel{false};
inline int step = -1;
inline std::atomic<double> started{0};
inline std::mutex lock;
inline std::vector<Msg> messages;
inline std::thread loader, worker;
inline pid_t server = -1;
inline std::string prompt, pending, serverPath = "llama-server";
struct Call { std::string id, name, args; };
inline std::vector<Call> calls;
inline std::string said;
inline std::vector<std::string> names;
inline std::atomic<int> view{-2};
inline json history = json::array();
inline std::string base, problem, raw, failure;
inline std::atomic<int> percent{-1};
inline curl_off_t offset = 0;

inline std::filesystem::path dir() {
    const char* home = std::getenv("HOME");
    return std::filesystem::path(home ? home : ".") / ".config" / "cell-tour";
}

inline size_t receive(char* data, size_t size, size_t count, void*) {
    pending.append(data, size * count);
    if (raw.size() < 4000) raw.append(data, size * count);
    size_t end;
    while ((end = pending.find('\n')) != std::string::npos) {
        std::string line = pending.substr(0, end);
        pending.erase(0, end + 1);
        if (line.rfind("data: {", 0) != 0) continue;
        json j = json::parse(line.substr(6), nullptr, false);
        if (j.is_discarded() || !j.contains("choices") || j["choices"].empty()) continue;
        json delta = j["choices"][0].value("delta", json::object());
        if (delta.contains("reasoning_content") && delta["reasoning_content"].is_string()) {
            std::lock_guard<std::mutex> g(lock);
            messages.back().thought += delta["reasoning_content"].get<std::string>();
        }
        if (delta.contains("content") && delta["content"].is_string()) {
            std::lock_guard<std::mutex> g(lock);
            messages.back().text += delta["content"].get<std::string>();
            said += delta["content"].get<std::string>();
        }
        if (delta.contains("tool_calls") && delta["tool_calls"].is_array()) {
            for (auto& t : delta["tool_calls"]) {
                size_t i = t.value("index", 0);
                if (i >= 16) continue;
                if (calls.size() <= i) calls.resize(i + 1);
                if (t.contains("id") && t["id"].is_string()) calls[i].id = t["id"].get<std::string>();
                if (!t.contains("function")) continue;
                auto& f = t["function"];
                if (f.contains("name") && f["name"].is_string()) calls[i].name += f["name"].get<std::string>();
                if (f.contains("arguments") && f["arguments"].is_string()) calls[i].args += f["arguments"].get<std::string>();
            }
        }
    }
    return size * count;
}

inline size_t discard(char*, size_t size, size_t count, void*) { return size * count; }
inline int progress(void*, curl_off_t, curl_off_t, curl_off_t, curl_off_t) { return stop || cancel ? 1 : 0; }

inline json tools() {
    json focus = {{"type", "function"}, {"function", {{"name", "focus_organelle"},
        {"description", "Zoom the camera to one part of the cell before talking about it."},
        {"parameters", {{"type", "object"}, {"properties", {{"name", {{"type", "string"}, {"enum", names}}}}}, {"required", json::array({"name"})}}}}}};
    json reset = {{"type", "function"}, {"function", {{"name", "reset_view"},
        {"description", "Show the whole cell again."},
        {"parameters", {{"type", "object"}, {"properties", json::object()}}}}}};
    return json::array({focus, reset});
}

inline std::string run(const Call& call) {
    if (call.name == "reset_view") {
        view = -1;
        return "Showing the whole cell.";
    }
    json a = json::parse(call.args, nullptr, false);
    if (call.name == "focus_organelle" && a.is_object() && a.contains("name") && a["name"].is_string()) {
        std::string wanted = a["name"].get<std::string>();
        for (size_t i = 0; i < names.size(); i++)
            if (names[i] == wanted) {
                view = (int)i;
                return "The camera now shows " + wanted + ". Describe it to the visitor.";
            }
    }
    return "Unknown tool or organelle.";
}

inline bool request(const json& body) {
    pending.clear();
    calls.clear();
    said.clear();
    raw.clear();
    failure.clear();
    std::string data = body.dump(-1, ' ', false, json::error_handler_t::replace);
    CURL* c = curl_easy_init();
    curl_slist* h = curl_slist_append(nullptr, "Content-Type: application/json");
    curl_easy_setopt(c, CURLOPT_URL, (std::string(base) + "/v1/chat/completions").c_str());
    curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(c, CURLOPT_POSTFIELDS, data.c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, receive);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_NOPROXY, "*");
    CURLcode r = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    if (r != CURLE_OK) failure = curl_easy_strerror(r);
    else if (code != 200) failure = "HTTP " + std::to_string(code) + ": " + raw.substr(0, 300);
    curl_slist_free_all(h);
    curl_easy_cleanup(c);
    return failure.empty();
}

inline void trim() {
    while (history.size() > 1 && history.dump(-1, ' ', false, json::error_handler_t::replace).size() > 4000) {
        history.erase(history.begin());
        while (history.size() > 1 && history[0]["role"] != "user") history.erase(history.begin());
    }
}

inline void follow(const std::string& reply) {
    auto lower = [](std::string t) {
        for (char& c : t) c = (char)std::tolower((unsigned char)c);
        return t;
    };
    std::string text = lower(reply);
    size_t best = std::string::npos;
    for (size_t i = 0; i < names.size(); i++) {
        size_t at = text.find(lower(names[i]));
        if (at < best) {
            best = at;
            view = (int)i;
        }
    }
}

inline void send(const std::string& text, bool hidden = false) {
    if (state != READY || busy || text.empty()) return;
    if (worker.joinable()) worker.join();
    busy = true;
    cancel = false;
    {
        std::lock_guard<std::mutex> g(lock);
        messages.push_back({"user", text, hidden});
        messages.push_back({"assistant", "", false});
    }
    worker = std::thread([text] {
        trim();
        size_t mark = history.size();
        std::string ask = text, word;
        for (char c : text)
            if (std::isalpha((unsigned char)c)) word += (char)std::tolower((unsigned char)c);
        bool tour = word == "next" || text == "Begin the tour.";
        if (tour) {
            step = text == "Begin the tour." ? 0 : step + 1;
            if (step < (int)names.size()) {
                view = step;
                ask = std::string(step == 0 ? "Say that you are a cell, say: Feel free to ask me questions about myself. Then introduce your " : "Introduce your ") + names[step] + ".";
            } else {
                view = -1;
                ask = "The tour is finished. Invite the visitor to ask questions.";
            }
        }
        history.push_back({{"role", "user"}, {"content", ask}});
        bool plain = tour, moved = tour;
        for (int round = 0; round < 4 && !stop; round++) {
            json all = json::array({{{"role", "system"}, {"content", prompt}}});
            for (auto& m : history) all.push_back(m);
            json body = {{"messages", all}, {"stream", true}, {"max_tokens", thinking ? 1200 : 250}, {"cache_prompt", true},
                {"chat_template_kwargs", {{"enable_thinking", thinking.load()}}}};
            if (!plain) {
                body["tools"] = tools();
                body["tool_choice"] = round < 2 ? "auto" : "none";
            }
            if (!request(body)) {
                if (cancel) {
                    while (history.size() > mark) history.erase(history.end() - 1);
                    break;
                }
                if (stop) break;
                if (!plain) {
                    plain = true;
                    while (history.size() > mark + 1) history.erase(history.end() - 1);
                    continue;
                }
                while (history.size() > mark) history.erase(history.end() - 1);
                std::lock_guard<std::mutex> g(lock);
                messages.back().text = "Request failed. " + failure;
                break;
            }
            if (said.empty() && calls.empty()) {
                std::lock_guard<std::mutex> g(lock);
                messages.back().text = "I ran out of room before answering. Turn Thinking off and ask again.";
            }
            json reply = {{"role", "assistant"}, {"content", said}};
            if (calls.empty()) {
                history.push_back(reply);
                if (!moved) follow(said);
                break;
            }
            json list = json::array();
            for (size_t i = 0; i < calls.size(); i++) {
                if (calls[i].id.empty()) calls[i].id = "call_" + std::to_string(history.size()) + "_" + std::to_string(i);
                list.push_back({{"id", calls[i].id}, {"type", "function"}, {"function", {{"name", calls[i].name}, {"arguments", calls[i].args}}}});
            }
            reply["tool_calls"] = list;
            moved = true;
            history.push_back(reply);
            for (const Call& call : calls)
                history.push_back({{"role", "tool"}, {"tool_call_id", call.id}, {"content", run(call)}});
            if (!said.empty()) break;
        }
        busy = false;
    });
}

inline void restart() {
    if (busy) return;
    if (worker.joinable()) worker.join();
    std::lock_guard<std::mutex> g(lock);
    messages.clear();
    history = json::array();
    view = -1;
    step = -1;
}

inline bool healthy() {
    CURL* c = curl_easy_init();
    curl_easy_setopt(c, CURLOPT_URL, (std::string(base) + "/health").c_str());
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, discard);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 2L);
    bool ok = curl_easy_perform(c) == CURLE_OK;
    curl_easy_cleanup(c);
    return ok;
}

inline std::string status() {
    std::ifstream f(dir() / "server.log");
    std::stringstream s;
    s << f.rdbuf();
    std::string all = s.str();
    while (!all.empty() && (all.back() == '\n' || all.back() == '\r')) all.pop_back();
    size_t cut = all.find_last_of("\r\n");
    return cut == std::string::npos ? all : all.substr(cut + 1);
}

inline std::string errors() {
    std::ifstream f(dir() / "server.log");
    std::string line, found;
    while (std::getline(f, line))
        if (line.find("error") != std::string::npos || line.find("failed") != std::string::npos) {
            found += line.substr(0, 110) + "\n";
            if (found.size() > 260) break;
        }
    return found.empty() ? status() : found;
}

inline std::filesystem::path model() { return dir() / "Qwen3.5-4B-Q4_K_M.gguf"; }

inline int freePort() {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof a;
    int port = 18642;
    if (bind(fd, (sockaddr*)&a, sizeof a) == 0 && getsockname(fd, (sockaddr*)&a, &len) == 0) port = ntohs(a.sin_port);
    close(fd);
    return port;
}

inline int downloading(void*, curl_off_t total, curl_off_t now, curl_off_t, curl_off_t) {
    if (total > 0) percent = (int)((offset + now) * 100 / (offset + total));
    return stop ? 1 : 0;
}

inline bool download() {
    std::filesystem::path part = model();
    part += ".part";
    offset = std::filesystem::exists(part) ? (curl_off_t)std::filesystem::file_size(part) : 0;
    FILE* f = std::fopen(part.c_str(), "ab");
    if (!f) return false;
    CURL* c = curl_easy_init();
    curl_easy_setopt(c, CURLOPT_URL, "https://huggingface.co/bartowski/Qwen_Qwen3.5-4B-GGUF/resolve/main/Qwen_Qwen3.5-4B-Q4_K_M.gguf");
    curl_easy_setopt(c, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_RESUME_FROM_LARGE, offset);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, downloading);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    CURLcode r = curl_easy_perform(c);
    curl_easy_cleanup(c);
    std::fclose(f);
    if (r != CURLE_OK) {
        problem = std::string("Download failed: ") + curl_easy_strerror(r);
        return false;
    }
    std::filesystem::rename(part, model());
    return true;
}

inline void start() {
    std::filesystem::create_directories(dir());
    percent = -1;
    state = LOADING;
    loader = std::thread([] {
        if (!std::filesystem::exists(model()) && !download()) {
            state = FAILED;
            return;
        }
        percent = -1;
        int port = freePort();
        base = "http://127.0.0.1:" + std::to_string(port);
        std::string log = (dir() / "server.log").string(), file = model().string(), number = std::to_string(port);
        for (int attempt = 0; attempt < 2 && !stop; attempt++) {
            server = fork();
            if (server == 0) {
                prctl(PR_SET_PDEATHSIG, SIGTERM);
                unsetenv("LLAMA_API_KEY");
                unsetenv("LLAMA_ARG_API_KEY_FILE");
                int fd = open(log.c_str(), O_WRONLY | O_CREAT | (attempt ? O_APPEND : O_TRUNC), 0644);
                dup2(fd, 1);
                dup2(fd, 2);
                std::vector<const char*> args{"llama-server", "-m", file.c_str(), "--host", "127.0.0.1", "--port", number.c_str(),
                    "-c", "8192", "-np", "1", "--jinja", "--reasoning-format", "deepseek"};
                if (attempt) args.insert(args.end(), {"-ngl", "0", "--device", "none"});
                args.push_back(nullptr);
                execvp(serverPath.c_str(), const_cast<char* const*>(args.data()));
                _exit(127);
            }
            while (!stop) {
                if (server < 0 || waitpid(server, nullptr, WNOHANG) == server) break;
                if (state == LOADING && healthy()) state = READY;
                usleep(500000);
            }
            if (stop) return;
            server = -1;
            if (state == READY) break;
        }
        problem = "llama-server stopped. " + errors();
        state = FAILED;
    });
}

inline void init(const std::string& appDir) {
    curl_global_init(CURL_GLOBAL_DEFAULT);
    if (std::filesystem::exists(appDir + "llama-server")) serverPath = appDir + "llama-server";
    std::ifstream f(appDir + "system_prompt.txt");
    std::stringstream s;
    s << f.rdbuf();
    prompt = s.str().empty() ? "You are an animal cell giving a tour of your organelles." : s.str();
    if (std::filesystem::exists(model())) start();
}

inline void shutdown() {
    stop = true;
    if (worker.joinable()) worker.join();
    if (loader.joinable()) loader.join();
    if (server > 0) {
        kill(server, SIGTERM);
        waitpid(server, nullptr, 0);
    }
    curl_global_cleanup();
}
}
