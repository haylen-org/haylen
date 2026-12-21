#pragma once

#include <gtest/gtest.h>

#include <memory>

#include "net/PeerHarness.hpp"

namespace haylen::net {

// The suite that every peer passes, of the engine and of plugins, which `PeerContractTests.cpp` holds and each transport instantiates with its harness.
class PeerContractTest : public ::testing::TestWithParam<PeerHarness::Factory> {
  protected:
    using Received = PeerHarness::Received;

    void SetUp() override {
        harness = GetParam()();
    }

    std::unique_ptr<PeerHarness> harness;
};

} // namespace haylen::net
