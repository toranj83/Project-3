#include "common.hpp"

#include <charconv>
#include <iostream>
#include <stdexcept>

namespace {
int number(const std::string& name, const std::string& text, int minimum) {
    int value = 0;
    auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc() || end != text.data() + text.size() || value < minimum)
        throw std::runtime_error("invalid value for " + name + ": " + text);
    return value;
}

Config parse(int argc, char** argv) {
    Config c;
    for (int i = 1; i < argc; i += 2) {
        const std::string k = argv[i];
        if (i + 1 >= argc) throw std::runtime_error("missing value for " + k);
        const std::string v = argv[i + 1];
        if (k == "--input") c.input = v;
        else if (k == "--out") c.out = v;
        else if (k == "--mode" && (v == "slots" || v == "multi")) c.mode = v;
        else if (k == "--board" && (v == "global" || v == "rw")) c.board = v;
        else if (k == "--producers") c.producers = number(k, v, 1);
        else if (k == "--workers") c.workers = number(k, v, 1);
        else if (k == "--queue") c.queue = number(k, v, 1);
        else if (k == "--slots") c.slots = number(k, v, 1);
        else if (k == "--readers") c.readers = number(k, v, 0);
        else if (k == "--read-ms") c.read_ms = number(k, v, 0);
        else if (k == "--cpu") c.total.cpu = number(k, v, 1);
        else if (k == "--mem") c.total.mem = number(k, v, 1);
        else if (k == "--gpu") c.total.gpu = number(k, v, 0);
        else throw std::runtime_error("unknown option or value: " + k + " " + v);
    }
    return c;
}
}  // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "counter") {
            run_counter_demo();
            return 0;
        }
        const Config cfg = parse(argc, argv);
        run_judge(cfg, load_jobs(cfg.input));
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
