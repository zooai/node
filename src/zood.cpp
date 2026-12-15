// Copyright (C) 2026, Zoo Labs Foundation. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause-Eco
//
// zood — the Zoo network's node: lux-cpp/node run on Zoo's built-in specs by
// default (Zoo mainnet 1/200200, testnet 2/200201, devnet 3/200202) while also
// accepting the canonical 9-environment registry via
// `--network <zoo|lux|hanzo> --environment <mainnet|testnet|devnet>` (with
// `--genesis-file` for environments without a built-in genesis).

#include "genesis.h"

#include <lux/node/spec.hpp>

#include <array>

namespace {

constexpr const char* kClient   = "zooai/zood/v0.1.7";
constexpr const char* kEndpoint = "https://api.zoo.ngo";
constexpr const char* kVm       = "/usr/local/libexec/lux/cevm";

const std::array<lux::node::Spec, 3> kSpecs{{
    {"mainnet", kClient, kEndpoint, 1, 200200, zoo::genesis::kMainnet, kVm, "zoo", "mainnet"},
    {"testnet", kClient, kEndpoint, 2, 200201, zoo::genesis::kTestnet, kVm, "zoo", "testnet"},
    {"devnet",  kClient, kEndpoint, 3, 200202, zoo::genesis::kDevnet,  kVm, "zoo", "devnet"},
}};

}  // namespace

int main(int argc, char** argv) { return lux::node::run(kSpecs, argc, argv); }
