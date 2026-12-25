// A C++ library as the world makes them: it needs libc and the C++ runtime, throws and catches, keeps objects per thread, and has
// something to do at the end. Its dependency `helper` stands beside it.
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

extern "C" int helper(int);

static int constructed;
struct Global {
    std::string text = "ready";
    int *ended = nullptr;
    Global() { constructed = (int)text.size(); }
    ~Global() {
        if (ended) *ended = 7;
    }
} global;

static int *drops;
struct Local {
    std::vector<int> seen;
    ~Local() {
        if (drops) ++*drops;
    }
};
static thread_local Local local;

__attribute__((noinline)) static int risky(int n) {
    if (n > 2) throw std::runtime_error("too large: " + std::to_string(n));
    return n;
}

extern "C" {
int constructed_count() { return constructed; }
int caught(int n) {
    try {
        return risky(n);
    } catch (const std::exception &e) {
        return (int)std::string(e.what()).size();
    }
}
int remember(int n) {
    local.seen.push_back(n);
    return (int)local.seen.size();
}
int through_helper(int n) { return helper(n) + 1; }
int system_error() {
    FILE *f = fopen("/no/such/file", "r");
    return f ? 0 : errno;
}
void count_drops(int *at) { drops = at; }
void watch_end(int *at) { global.ended = at; }
}
