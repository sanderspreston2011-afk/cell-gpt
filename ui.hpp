#pragma once
#include <raylib.h>
#include <cstdio>
#include <string>
#include <vector>
#include "chat.hpp"

namespace ui {
inline Font font;
inline std::string input, queued;
inline float scroll = 0;
inline bool greeted = false;

inline void load() {
    std::string path;
    if (FILE* p = popen("fc-match -f '%{file}' 'sans:fontformat=TrueType'", "r")) {
        char buf[512];
        if (fgets(buf, sizeof buf, p)) path = buf;
        pclose(p);
    }
    std::vector<int> cp;
    for (int i = 32; i < 384; i++) cp.push_back(i);
    for (int i = 0x2010; i < 0x2030; i++) cp.push_back(i);
    font = path.empty() ? GetFontDefault() : LoadFontEx(path.c_str(), 18, cp.data(), (int)cp.size());
}

inline void text(const std::string& s, float x, float y, Color c) { DrawTextEx(font, s.c_str(), {(float)(int)x, (float)(int)y}, 18, 0, c); }
inline float width(const std::string& s) { return MeasureTextEx(font, s.c_str(), 18, 0).x; }

inline std::vector<std::string> wrap(const std::string& s, float max) {
    std::vector<std::string> out;
    std::string line, word;
    for (size_t i = 0; i <= s.size(); i++) {
        char c = i < s.size() ? s[i] : '\n';
        if (c != ' ' && c != '\n') { word += c; continue; }
        if (!line.empty() && width(line + " " + word) > max) { out.push_back(line); line.clear(); }
        line += (line.empty() ? "" : " ") + word;
        word.clear();
        if (c == '\n') { out.push_back(line); line.clear(); }
    }
    return out;
}

inline Rectangle card{0, 0, 0, 0};
inline std::string last;

inline Rectangle prompt() {
    float w = GetScreenWidth() - 40.0f;
    if (w > 760) w = 760;
    return {(GetScreenWidth() - w) / 2, GetScreenHeight() - 76.0f, w, 56};
}

inline bool blocked(Vector2 m) { return CheckCollisionPointRec(m, card) || m.y > prompt().y - 50; }

inline bool button(Rectangle r, const char* label, bool enabled) {
    bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRec(r, BLACK);
    DrawRectangleLinesEx(r, 1, hover ? WHITE : DARKGRAY);
    text(label, r.x + (r.width - width(label)) / 2, r.y + (r.height - 18) / 2, enabled ? WHITE : GRAY);
    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

inline void type() {
    static bool textWorks = false;
    for (int ch = GetCharPressed(); ch > 0; ch = GetCharPressed()) {
        textWorks = true;
        int n = 0;
        const char* u = CodepointToUTF8(ch, &n);
        input.append(u, n);
    }
    bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    bool control = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    for (int key = GetKeyPressed(); key > 0; key = GetKeyPressed()) {
        if (textWorks || control || key < 32 || key > 96) continue;
        char c = (char)key;
        if (c >= 'A' && c <= 'Z') {
            if (!shift) c += 32;
        } else if (shift) {
            const std::string plain = "1234567890-=[];',./\\`", upper = "!@#$%^&*()_+{}:\"<>?|~";
            size_t at = plain.find(c);
            if (at != std::string::npos) c = upper[at];
        }
        input += c;
    }
}

inline void draw(Vector2 anchor, const std::string& title) {
    float sw = (float)GetScreenWidth(), sh = (float)GetScreenHeight();
    Rectangle box = prompt();
    DrawRectangleRec(box, BLACK);
    DrawRectangleLinesEx(box, 2, chat::state == chat::READY ? WHITE : DARKGRAY);
    card = {0, 0, 0, 0};

    type();
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !input.empty()) {
        while (input.size() > 1 && (input.back() & 0xC0) == 0x80) input.pop_back();
        input.pop_back();
    }
    if (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_V) && GetClipboardText()) input += GetClipboardText();
    bool submit = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    if (button({box.x + box.width - 96, box.y + 9, 86, 38}, "Send", !input.empty())) submit = true;
    if (submit && !input.empty()) { queued = input; input.clear(); }

    std::string shown = input;
    while (width(shown) > box.width - 140) {
        shown.erase(0, 1);
        while (!shown.empty() && (shown[0] & 0xC0) == 0x80) shown.erase(0, 1);
    }
    if (!input.empty()) text(shown + "_", box.x + 18, box.y + 19, WHITE);
    else if (!queued.empty()) text("Your question will be sent in a moment...", box.x + 18, box.y + 19, GRAY);
    else text("| I am a cell. Feel free to ask me questions about myself.", box.x + 18, box.y + 19, GRAY);
    if (chat::state == chat::READY && !queued.empty()) {
        greeted = true;
        if (chat::busy) chat::cancel = true;
        else { chat::send(queued); queued.clear(); }
    }

    if (chat::state != chat::READY) {
        std::string msg = "Your guide is Qwen 3.5 4B. Installing downloads about 3 GB. No account or API key is needed.";
        if (chat::state == chat::FAILED) msg = chat::problem.substr(0, 300);
        if (chat::state == chat::LOADING)
            msg = chat::percent >= 0 ? "Downloading model: " + std::to_string(chat::percent) + "%" : std::string("Loading the model...");
        card = {sw / 2 - 210, sh / 2 - 100, 420, 200};
        DrawRectangleRec(card, BLACK);
        DrawRectangleLinesEx(card, 1, WHITE);
        float y = card.y + 20;
        for (auto& l : wrap(msg, 380)) {
            if (y > card.y + 120) break;
            text(l, card.x + 20, y, WHITE);
            y += 23;
        }
        if (chat::state != chat::LOADING &&
            button({card.x + 100, card.y + 145, 220, 38}, chat::state == chat::FAILED ? "Try again" : "Install Qwen 3.5 4B", true)) {
            if (chat::loader.joinable()) chat::loader.join();
            chat::start();
        }
        return;
    }
    if (!greeted) { greeted = true; chat::send("Begin the tour.", true); }

    std::string note, asked, thought;
    {
        std::lock_guard<std::mutex> g(chat::lock);
        for (auto& m : chat::messages) {
            if (m.role == "user") asked = m.hidden ? "" : m.text;
            else { note = m.text; thought = m.thought; }
        }
    }
    static double since = 0;
    static bool was = false;
    if (chat::busy && !was) since = GetTime();
    was = chat::busy;
    std::string heading = title;
    if (chat::busy) heading += "  (" + std::to_string((int)(GetTime() - since)) + "s)";
    if (note.empty() && thought.empty() && chat::busy) note = "Reading the prompt...";
    if (!note.empty() || !thought.empty()) {
        float w = sw < 900 ? sw * 0.42f : 380;
        std::vector<std::string> lines;
        if (!thought.empty()) lines = wrap("Thinking: " + thought, w - 32);
        size_t grey = lines.size();
        if (!thought.empty() && !note.empty()) lines.push_back("");
        if (!note.empty())
            for (auto& l : wrap(note, w - 32)) lines.push_back(l);
        float top = asked.empty() ? 48.0f : 74.0f;
        float h = top + lines.size() * 23.0f + 14, most = box.y - 80;
        if (h > most) h = most;
        float x = anchor.x + 110, y = anchor.y - h / 2;
        if (x + w > sw - 16) x = sw - 16 - w;
        if (y + h > box.y - 62) y = box.y - 62 - h;
        if (y < 16) y = 16;
        card = {x, y, w, h};
        DrawLineEx(anchor, {x, y + 24}, 2, WHITE);
        DrawCircleV(anchor, 5, WHITE);
        DrawRectangleRec(card, {0, 0, 0, 225});
        DrawRectangleLinesEx(card, 1, WHITE);
        text(heading, x + 16, y + 14, SKYBLUE);
        if (!asked.empty()) {
            std::vector<std::string> q = wrap("You asked: " + asked, w - 32);
            text(q[0] + (q.size() > 1 ? "..." : ""), x + 16, y + 40, GRAY);
        }
        if (note + thought != last) { last = note + thought; scroll = 0; }
        float view = h - top - 8, total = lines.size() * 23.0f;
        if (CheckCollisionPointRec(GetMousePosition(), card)) scroll -= GetMouseWheelMove() * 46;
        float limit = total > view ? total - view : 0;
        if (chat::busy) scroll = limit;
        scroll = scroll < 0 ? 0 : scroll > limit ? limit : scroll;
        BeginScissorMode((int)x, (int)(y + top), (int)w, (int)view);
        for (size_t i = 0; i < lines.size(); i++) text(lines[i], x + 16, y + top + i * 23.0f - scroll, i < grey ? GRAY : WHITE);
        EndScissorMode();
    }

    if (button({box.x, box.y - 44, 90, 34}, "Next", !chat::busy)) chat::send("next");
    if (button({box.x + 100, box.y - 44, 130, 34}, "Restart tour", !chat::busy)) { chat::restart(); greeted = false; }

    if (button({box.x + box.width - 150, box.y - 44, 150, 34}, chat::thinking ? "Thinking: on" : "Thinking: off", !chat::busy))
        chat::thinking = !chat::thinking;
}
}
