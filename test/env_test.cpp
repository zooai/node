// Copyright (C) 2026, Zoo Labs Foundation. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause-Eco
//
// env_test.cpp — verifies zood's 9-environment CLI ({zoo, lux, hanzo} x
// {mainnet, testnet, devnet}), built-in Zoo genesis, --genesis-file loading,
// --help, and isolated signing domains across all 9 environments.

#include <lux/node/network.hpp>
#include <lux/node/spec.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

using namespace lux::node;

namespace {

int  g_fail = 0;
void check(bool ok, const std::string& what) {
    std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++g_fail;
}

std::string read_all(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

int exec_zood(const std::string& bin, const std::vector<std::string>& args) {
    std::vector<char*> argv;
    std::vector<std::string> copy;
    copy.reserve(args.size() + 1);
    copy.push_back(bin);
    for (const auto& a : args) copy.push_back(a);
    for (auto& s : copy) argv.push_back(s.data());
    argv.push_back(nullptr);

    const pid_t pid = ::fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        ::execv(bin.c_str(), argv.data());
        ::_exit(127);
    }
    int status = 0;
    if (::waitpid(pid, &status, 0) < 0) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: zood_env_test <path-to-zood>\n");
        return 2;
    }
    const std::string zood = argv[1];
    std::printf("zood — 9-environment CLI & built-in genesis test (%s)\n\n", zood.c_str());

    // 1. --help exits 0 cleanly.
    check(exec_zood(zood, {"--help"}) == 0, "zood --help exits 0");

    // 2. Built-in Zoo specs work with default, legacy --network, and
    //    canonical --network zoo --environment <env> without --genesis-file.
    char tmpl[] = "/tmp/zood-env-test-XXXXXX";
    const char* raw_dir = ::mkdtemp(tmpl);
    if (!raw_dir) {
        std::perror("mkdtemp");
        return 1;
    }
    const std::string dir(raw_dir);

    check(exec_zood(zood, {"--data", dir, "--publish"}) == 0,
          "default (no flags) publishes Zoo mainnet with built-in genesis");
    const std::string default_line = read_all(dir + "/published");

    check(exec_zood(zood, {"--network", "zoo", "--environment", "mainnet",
                           "--data", dir, "--publish"}) == 0,
          "--network zoo --environment mainnet uses built-in Zoo mainnet genesis");
    check(read_all(dir + "/published") == default_line,
          "default and --network zoo --environment mainnet produce identical committee line");

    check(exec_zood(zood, {"--network", "testnet", "--data", dir, "--publish"}) == 0,
          "legacy --network testnet uses built-in Zoo testnet genesis");
    const std::string legacy_testnet = read_all(dir + "/published");

    check(exec_zood(zood, {"--network", "zoo", "--environment", "testnet",
                           "--data", dir, "--publish"}) == 0,
          "--network zoo --environment testnet matches legacy --network testnet");
    check(read_all(dir + "/published") == legacy_testnet,
          "legacy and canonical Zoo testnet committee lines match");

    check(exec_zood(zood, {"--network", "zoo", "--environment", "devnet",
                           "--data", dir, "--publish"}) == 0,
          "--network zoo --environment devnet uses built-in Zoo devnet genesis");

    // 3. All 9 environments ({zoo, lux, hanzo} x {mainnet, testnet, devnet})
    //    publish cleanly (Zoo built-in; Lux/Hanzo via --genesis-file) and yield
    //    9 distinct committee lines (isolated signing domains & chain IDs).
    std::set<std::string> all_lines;
    bool all_ok = true;
    for (const auto& env : environments()) {
        std::vector<std::string> args{"--network", env.network,
                                      "--environment", env.environment,
                                      "--data", dir, "--publish"};
        if (env.network != "zoo") {
            const std::string gpath = dir + "/" + env.network + "-" + env.environment + ".json";
            std::ofstream(gpath) << R"({"config":{"chainId":)" << env.evm_chain_id
                                 << R"(},"alloc":{}})";
            args.push_back("--genesis-file");
            args.push_back(gpath);
        }
        if (exec_zood(zood, args) != 0) all_ok = false;
        all_lines.insert(read_all(dir + "/published"));
    }
    check(all_ok, "all 9 environments publish cleanly via zood CLI");
    check(all_lines.size() == 9,
          "all 9 environments produce pairwise distinct committee proofs");

    // 4. Refusals: missing --genesis-file for non-Zoo env, mismatched chainId,
    //    and unknown environment.
    check(exec_zood(zood, {"--network", "lux", "--environment", "mainnet",
                           "--data", dir, "--publish"}) == 2,
          "--network lux --environment mainnet without --genesis-file is refused");
    {
        const std::string wrong = dir + "/wrong.json";
        std::ofstream(wrong) << R"({"config":{"chainId":200200},"alloc":{}})";
        check(exec_zood(zood, {"--network", "hanzo", "--environment", "mainnet",
                               "--genesis-file", wrong, "--data", dir, "--publish"}) == 2,
              "--genesis-file with wrong chainId for hanzo/mainnet is refused");
    }
    check(exec_zood(zood, {"--network", "zoo", "--environment", "staging",
                           "--data", dir, "--publish"}) == 2,
          "unknown --environment is refused");

    std::filesystem::remove_all(dir);

    std::printf("\n%s\n", g_fail == 0 ? "PASS" : "FAIL");
    return g_fail == 0 ? 0 : 1;
}
