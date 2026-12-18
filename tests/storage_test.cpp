#include "storage.h"
#include <cassert>
#include <thread>
using namespace glass;
int main() {
    char dir[] = "build/favs.XXXXXX";
    assert(mkdtemp(dir));
    std::string file = std::string(dir) + "/data", out;
    Fav a{true, "One", R"({"preset":1})"}, b{true, "Two", R"({"preset":2})"};
    assert(parseState(a.state, out) && out == a.state);
    for (auto bad : {"{", "{}", R"({"preset":1,})", R"({"preset":1,"patch":"0A"})", R"({"version":3,"preset":1})", R"({"preset":1,"card_hi":2})"})
        assert(!parseState(bad, out));
    FavBank first, second;
    std::thread t([&] { assert(commitBank(file, "", first, -1, a) >= 0); });
    assert(commitBank(file, "", second, -1, b) >= 0);
    t.join();
    assert(readBank(file, "", first) && first[0].name != first[1].name && first[1].used);
    assert(commitBank(file, "", first, 0, first[1]) == -3);
    assert(!replaceFile(file, [](FILE* f) { fputs("partial", f); return false; }));
    assert(readBank(file, "", second) && second[0].used && second[1].used);
    assert(commitBank(file, "", first, 0, first[0]) == 0);
    assert(truncate(file.c_str(), 13) == 0);
    assert(!readBank(file, "", second) && second[0].used);
    assert(commitBank(file, "", second, -1, a) < 0);
    unlink(file.c_str()); unlink((file + ".lock").c_str()); rmdir(dir);
    puts("OK: state and concurrent favourites");
}
