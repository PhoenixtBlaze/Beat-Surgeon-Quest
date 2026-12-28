#pragma once
#include <cstdio>
#include <string>
// Stands in for the game's side when checking the network code on its own
struct TestLog {
    template <class... A> void error(char const* what, A&&...) { puts(what); }
    template <class... A> void warn(char const*, char const* a, std::string const& b, int c) { printf("%s %s: curl error %d\n", a, b.c_str(), c); }
};
inline TestLog logger;
