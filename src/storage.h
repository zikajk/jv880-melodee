#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <set>
#include <string>
#include <string_view>
#include <sys/file.h>
#include <unistd.h>
#include <vector>

namespace glass {
// The v1/v2 engine format is a flat object of integer fields and one optional
// patch image. Canonicalize it for the old engine's literal key lookup.
inline bool parseState(std::string_view s, std::string& out) {
    if (s.empty() || s.size() > 16384) return false;
    if (s.back() == '\0') s.remove_suffix(1);
    auto space = [&] { s.remove_prefix(std::min(s.size(), s.find_first_not_of(" \t\r\n"))); };
    auto take = [&](char c) {
        space();
        if (s.empty() || s.front() != c) return false;
        s.remove_prefix(1);
        return true;
    };
    if (!take('{')) return false;
    std::set<std::string_view> keys;
    std::string result = "{";
    int mode = 0;
    do {
        if (!take('"')) return false;
        auto n = s.find('"');
        if (n == 0 || n > 96) return false;
        auto name = s.substr(0, n);
        if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != name.npos
            || !keys.insert(name).second) return false;
        s.remove_prefix(n + 1);
        if (!take(':')) return false;
        if (keys.size() > 1) result += ',';
        result += '"'; result += name; result += "\":";
        space();
        if (name == "patch") {
            if (!take('"') || s.find('"') != 362 * 2) return false;
            auto bytes = s.substr(0, 362 * 2);
            if (bytes.find_first_not_of("0123456789abcdefABCDEF") != bytes.npos) return false;
            result += '"'; result += bytes; result += '"';
            s.remove_prefix(bytes.size() + 1);
        } else {
            int value;
            auto r = std::from_chars(s.data(), s.data() + s.size(), value);
            if (r.ec != std::errc{}) return false;
            auto digits = s.substr(0, r.ptr - s.data());
            if (digits.front() == '-') digits.remove_prefix(1);
            if (digits.size() > 1 && digits[0] == '0') return false;
            if (name == "version" && value != 1 && value != 2) return false;
            if (name == "mode") mode = value;
            if (name == "preset" && (value < 0 || value >= 192 + 32 * 256)) return false;
            if ((name == "card_hi" || name == "card_lo") && (value < 0 || value > 65535)) return false;
            if (name == "card_local" && (value < -1 || value >= 256)) return false;
            if (name == "part" && (value < 0 || value > 7)) return false;
            if (name == "performance" && (value < 0 || value >= 48)) return false;
            result += std::to_string(value);
            s.remove_prefix(r.ptr - s.data());
        }
    } while (take(','));
    if (!take('}')) return false;
    space();
    if (!s.empty() || (mode != 0 && mode != 1) || !keys.count(mode ? "performance" : "preset")) return false;
    auto fields = keys.count("card_hi") + keys.count("card_lo") + keys.count("card_local");
    if (fields && fields != 3) return false;
    out = result + '}';
    return out.size() < 16384;
}

// A fresh file description for each transaction also serializes separate
// dlopen copies of the plug-in. Never lock the inode replaced by rename().
struct FileLock {
    int fd;
    explicit FileLock(const std::string& path) : fd(open((path + ".lock").c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600)) {
        if (fd >= 0 && flock(fd, LOCK_EX) != 0) { close(fd); fd = -1; }
    }
    FileLock(const FileLock&) = delete;
    ~FileLock() { if (fd >= 0) close(fd); }
};

template<class Writer> bool replaceFile(const std::string& path, Writer write) {
    std::string tmp = path + ".XXXXXX";
    int fd = mkstemp(tmp.data());
    if (fd < 0) return false;
    FILE* f = fdopen(fd, "wb");
    bool ok = false;
    if (f) {
        ok = write(f) && !ferror(f) && fflush(f) == 0 && fsync(fd) == 0;
        if (fclose(f) != 0) ok = false;
    } else close(fd);
    if (ok && rename(tmp.c_str(), path.c_str()) == 0) return true;
    unlink(tmp.c_str());
    return false;
}

struct Fav { bool used = false; std::string name, state; };
using FavBank = std::vector<Fav>;
constexpr int slots = 64;
inline bool readBank(const std::string& path, const std::string& fallback, FavBank& bank) {
    FavBank next(slots);
    FILE* f = fopen(path.c_str(), "rb");
    if (!f && errno == ENOENT && !fallback.empty()) f = fopen(fallback.c_str(), "rb");
    if (!f) {
        if (errno != ENOENT) return false;
        bank.swap(next);
        return true;
    }
    // JVF1 is little-endian, like both supported targets.
    auto read = [&](void* dest, size_t n) { return fread(dest, 1, n, f) == n; };
    auto text = [&](std::string& dest, uint32_t max) {
        uint32_t n;
        if (!read(&n, 4) || n > max) return false;
        dest.resize(n);
        return read(dest.data(), n);
    };
    char magic[4]; uint32_t count;
    bool ok = read(magic, 4) && !memcmp(magic, "JVF1", 4) && read(&count, 4) && count == slots;
    for (auto& v : next) {
        unsigned char used;
        if (!ok || !read(&used, 1) || used > 1 || !text(v.name, 256) || !text(v.state, 16384)
            || (used ? !parseState(v.state, v.state) : !v.state.empty())) { ok = false; break; }
        v.used = used;
    }
    ok = ok && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (ok) bank.swap(next);
    return ok;
}

// On addition choose a free slot in the latest bank. On removal compare the
// exact sound the user confirmed, so a reused slot cannot lose a new sound.
inline int commitBank(const std::string& path, const std::string& fallback, FavBank& bank, int slot, Fav sound) {
    FileLock lock(path);
    FavBank next;
    if (lock.fd < 0 || !readBank(path, fallback, next)) return -1;
    if (slot < 0) {
        if (!sound.used || sound.name.size() > 256 || !parseState(sound.state, sound.state)) return -1;
        slot = 0;
        while (slot < slots && next[slot].used) ++slot;
        if (slot == slots) return -2;
        next[slot] = std::move(sound);
    } else {
        if (slot >= slots || !next[slot].used || next[slot].name != sound.name || next[slot].state != sound.state) return -3;
        next[slot] = {};
    }
    if (!replaceFile(path, [&](FILE* f) {
        auto put = [&](const void* src, size_t n) { return fwrite(src, 1, n, f) == n; };
        auto text = [&](const std::string& s) { uint32_t n = s.size(); return put(&n, 4) && put(s.data(), n); };
        uint32_t count = next.size();
        if (!put("JVF1", 4) || !put(&count, 4)) return false;
        for (auto& v : next) {
            unsigned char used = v.used;
            if (!put(&used, 1) || !text(v.name) || !text(v.state)) return false;
        }
        return true;
    })) return -1;
    bank.swap(next);
    return slot;
}
} // namespace glass
