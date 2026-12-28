// A small JSON reader for files that players write, by hand or with a language model: it remembers the line of every
// value, so that whoever reads one can say where it went wrong, and forgives comments and a comma too many.
// It never throws and never trusts its input. Standard C++17, no engine dependency.
#pragma once
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace board {

struct Json {
    enum Kind { Null, Flag, Number, Text, List, Table } kind = Null;
    int line = 0;
    bool flag = false;
    double number = 0;
    std::string text;
    std::vector<Json> list;
    std::vector<Json> table;  // in the order of the file
    std::string key;          // of one that is in a table

    const Json* find(const std::string& name) const { for (const Json& one : table) if (one.key == name) return &one; return nullptr; }
    const char* kindName() const { static const char* const names[] = {"null", "true or false", "a number", "text", "a list [ ]", "a table { }"}; return names[kind]; }

    // Fills `to`, or says what is wrong, with the line.
    static std::string read(const std::string& from, Json& to) {
        Reader r{from, 0, 1, ""};
        if (from.compare(0, 3, "\xEF\xBB\xBF") == 0) r.at = 3;
        if (!r.value(to, 0) || !r.gap()) return r.wrong;
        if (r.at < from.size()) { r.fail("there is something after the end of the level"); return r.wrong; }
        return "";
    }

private:
    struct Reader {
        const std::string& s;
        size_t at;
        int line;
        std::string wrong;

        bool fail(const std::string& what) { if (wrong.empty()) wrong = "line " + std::to_string(line) + ": " + what; return false; }
        // Past spaces and comments.
        bool gap() {
            while (at < s.size()) {
                const char c = s[at];
                if (c == '\n') { ++line; ++at; }
                else if (c == ' ' || c == '\t' || c == '\r') ++at;
                else if (c == '/' && at + 1 < s.size() && s[at + 1] == '/') while (at < s.size() && s[at] != '\n') ++at;
                else if (c == '/' && at + 1 < s.size() && s[at + 1] == '*') {
                    const size_t end = s.find("*/", at + 2);
                    if (end == std::string::npos) return fail("this comment never ends");
                    for (; at < end; ++at) line += s[at] == '\n';
                    at += 2;
                } else break;
            }
            return true;
        }
        bool word(const char* w) { const size_t n = std::char_traits<char>::length(w); if (s.compare(at, n, w) != 0) return false; at += n; return true; }
        bool value(Json& to, int deep) {
            if (!gap()) return false;
            if (deep > 12) return fail("too many brackets inside each other");
            to.line = line;
            if (at >= s.size()) return fail("the file ends too early. Is a bracket missing?");
            const char c = s[at];
            if (c == '{' || c == '[') return many(to, c == '{', deep);
            if (c == '"') { to.kind = Text; return quoted(to.text); }
            if (word("true")) { to.kind = Flag; to.flag = true; return true; }
            if (word("false")) { to.kind = Flag; return true; }
            if (word("null")) return true;
            return digits(to);
        }
        bool digits(Json& to) {
            const size_t from = at;
            while (at < s.size() && ((s[at] >= '0' && s[at] <= '9') || s[at] == '-' || s[at] == '+' || s[at] == '.' || s[at] == 'e' || s[at] == 'E')) ++at;
            const std::string n = s.substr(from, at - from);
            char* end = nullptr;
            to.kind = Number;
            to.number = n.empty() ? 0 : std::strtod(n.c_str(), &end);
            if (n.empty()) return fail(std::string("didn't expect '") + (s[at] >= 32 && s[at] < 127 ? s[at] : '?') + "' here. Text needs \"quotes\", and sums have to be worked out");
            if (*end || !std::isfinite(to.number)) return fail("'" + n.substr(0, 30) + "' is not a number");
            return true;
        }
        bool quoted(std::string& to) {
            for (++at; at < s.size() && s[at] != '"'; ++at) {
                if (s[at] == '\n') return fail("this text has no closing quote");
                if (s[at] != '\\') { to += s[at]; continue; }
                if (++at >= s.size()) break;
                const char c = s[at];
                if (c == 'n' || c == 't' || c == 'r') to += ' ';
                else if (c == '"' || c == '\\' || c == '/') to += c;
                else return fail(std::string("\\") + (c >= 32 && c < 127 ? c : '?') + " can't be used in text here");
            }
            if (at >= s.size()) return fail("this text has no closing quote");
            ++at;
            return true;
        }
        bool many(Json& to, bool named, int deep) {
            const char close = named ? '}' : ']';
            to.kind = named ? Table : List;
            const int opened = line;
            for (++at;;) {
                if (!gap()) return false;
                if (at >= s.size()) return fail(std::string("the file ends before the '") + (named ? '{' : '[') + "' of line " + std::to_string(opened) + " is closed");
                if (s[at] == close) { ++at; return true; }
                std::string title;
                if (named) {
                    if (s[at] != '"') return fail("expected a name in \"quotes\" here");
                    if (!quoted(title) || !gap()) return false;
                    if (at >= s.size() || s[at] != ':') return fail("expected a ':' after \"" + title.substr(0, 40) + "\"");
                    ++at;
                    if (to.find(title)) return fail("\"" + title.substr(0, 40) + "\" is there twice");
                }
                Json one;
                if (!value(one, deep + 1)) return false;
                if (named) { one.key = std::move(title); to.table.push_back(std::move(one)); } else to.list.push_back(std::move(one));
                if (!gap()) return false;
                if (at < s.size() && s[at] == ',') ++at;
                else if (at < s.size() && s[at] != close) return fail(std::string("expected a ',' or a '") + close + "' here");
            }
        }
    };
};

}  // namespace board
