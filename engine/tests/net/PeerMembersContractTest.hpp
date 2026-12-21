#pragma once

#include <gtest/gtest.h>

#include <memory>

#include "net/PeerMembersHarness.hpp"

namespace haylen::net {

// The suite of the transports whose peers also join as members, which `PeerMembersContractTests.cpp` holds and each such transport instantiates with its harness.
class PeerMembersContractTest : public ::testing::TestWithParam<PeerMembersHarness::Factory> {
  protected:
    using Received = PeerHarness::Received;

    void SetUp() override {
        harness = GetParam()();
    }

    std::unique_ptr<PeerMembersHarness> harness;
};

} // namespace haylen::net
