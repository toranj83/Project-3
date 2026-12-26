#include "common.hpp"

#include <charconv>
#include <fstream>
#include <stdexcept>
#include <unordered_set>

std::vector<Job> load_jobs(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("cannot open input file: " + path);

    auto read_line = [&in](std::string& line) {
        if (!std::getline(in, line)) return false;
        if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line ending
        return true;
    };

    std::string line;
    if (!read_line(line) || line != "id,user,cpu,mem,gpu,duration_ms,accepted")
        throw std::runtime_error("invalid header");

    std::vector<Job> jobs;
    std::unordered_set<long long> ids;
    for (long long row = 2; read_line(line); ++row) {
        const auto fail = [row](const std::string& why) {
            throw std::runtime_error("line " + std::to_string(row) + ": " + why);
        };
        long long v[7];
        const char* p = line.data();
        const char* end = p + line.size();
        for (int i = 0; i < 7; ++i) {
            auto [next, ec] = std::from_chars(p, end, v[i]);
            if (ec != std::errc() || v[i] < 0) fail("expected a non-negative integer");
            p = next;
            if (i < 6) {
                if (p == end || *p != ',') fail("expected 7 columns");
                ++p;
            }
        }
        if (p != end) fail("unexpected text after last column");
        if (v[0] == 0 || v[1] == 0) fail("id and user must be positive");
        if (v[6] > 1) fail("accepted must be 0 or 1");
        if (!ids.insert(v[0]).second) fail("duplicate submission id");

        Job job;
        job.id = v[0];
        job.user = v[1];
        job.need = {v[2], v[3], v[4]};
        job.duration_ms = v[5];
        job.accepted = static_cast<int>(v[6]);
        jobs.push_back(job);
    }
    if (in.bad()) throw std::runtime_error("error while reading input");
    return jobs;
}
