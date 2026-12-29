#include "haylen/net/PeerWatch.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "net/WatchedPeer.hpp"

namespace haylen::net {

PeerWatch::PeerWatch() = default;

PeerWatch::~PeerWatch() = default;

std::shared_ptr<PeerWatch> PeerWatch::create() {
    return std::shared_ptr<PeerWatch>(new PeerWatch());
}

// Each peer draws its losses and delays from two seeds of its own.
Peer PeerWatch::watch(Peer peer, const core::Lifetime& transport, const core::Lifetime& owner) {
    return follow(std::make_unique<WatchedPeer>(shared_from_this(), std::move(peer), nextSeed, WatchedPeer::Bounds{.transport = transport, .owner = owner}));
}

Peer PeerWatch::borrow(const PeerClient& peer, const core::Lifetime& lifetime) {
    auto borrowed = std::make_unique<WatchedPeer>(shared_from_this(), Peer(peer), nextSeed, WatchedPeer::Bounds{.transport = lifetime, .owner = {}}, WatchedPeer::Ownership::Borrowed);
    if (findPeer(peer) != nullptr) {
        borrowed->setCarrier();
    }

    return follow(std::move(borrowed));
}

Peer PeerWatch::follow(std::unique_ptr<WatchedPeer> peer) {
    nextSeed += 2;
    const PeerClient client = peer->getClient();
    peers.push_back(std::move(peer));
    return Peer(client);
}

core::Lifetime PeerWatch::getPeerLifetime(const PeerClient& peer) const {
    return requirePeer(peer).getLifetime();
}

void PeerWatch::setCarrier(const Peer& peer) {
    if (WatchedPeer* const watched = findPeer(peer.getClient())) {
        watched->setCarrier();
    }
}

void PeerWatch::setConditions(const NetworkConditions& value) {
    value.validate();
    conditions = value;
}

void PeerWatch::update(double seconds) {
    time = seconds;
    for (const std::unique_ptr<WatchedPeer>& peer : peers) {
        peer->flush();
    }

    handOverRecordings();
    const double passed = time - measured;
    if (passed < kMeasureInterval) {
        return;
    }

    measured = time;
    for (const std::unique_ptr<WatchedPeer>& peer : peers) {
        peer->measure(passed);
    }
}

// A receiver runs code of the app, which may end more recordings.
void PeerWatch::handOverRecordings() {
    for (Ended& ended : std::exchange(endedRecordings, {})) {
        ended.receiver(ended.localPlayer, std::move(ended.recording));
    }
}

bool PeerWatch::hasWaiting() const noexcept {
    return std::ranges::any_of(peers, [](const std::unique_ptr<WatchedPeer>& peer) { return peer->hasWaiting(); });
}

void PeerWatch::readConnections(std::vector<Connection>& connections) const {
    connections.clear();
    for (const std::unique_ptr<WatchedPeer>& peer : peers) {
        if (!peer->isCarrier()) {
            peer->readConnections(connections);
        }
    }
}

void PeerWatch::startRecording(const PeerClient& peer, std::size_t maxBytes, RecordingEnded ended, Recorder recorder, core::Lifetime owner) {
    requirePeer(peer).startRecording(recorder, maxBytes, owner.guard(std::move(ended)));
}

std::vector<std::byte> PeerWatch::stopRecording(const PeerClient& peer) {
    return requirePeer(peer).stopRecording();
}

void PeerWatch::stopRecordings(Recorder recorder) {
    for (const std::unique_ptr<WatchedPeer>& peer : peers) {
        peer->endRecording(recorder);
    }

    handOverRecordings();
}

bool PeerWatch::isRecording(const PeerClient& peer, Recorder recorder) const {
    return requirePeer(peer).isRecording(recorder);
}

void PeerWatch::forEachPeer(core::FunctionRef<void(const PeerClient& peer)> visitor) const {
    for (const std::unique_ptr<WatchedPeer>& peer : peers) {
        if (!peer->isCarrier()) {
            visitor(peer->getClient());
        }
    }
}

WatchedPeer* PeerWatch::findPeer(const PeerClient& peer) const noexcept {
    const PeerProvider* provider = PeerProvider::findProvider(peer.getObject());
    const auto found = std::ranges::find_if(peers, [provider](const std::unique_ptr<WatchedPeer>& known) { return known.get() == provider; });
    return found == peers.end() ? nullptr : found->get();
}

WatchedPeer& PeerWatch::requirePeer(const PeerClient& peer) const {
    WatchedPeer* const found = findPeer(peer);
    if (found == nullptr) {
        throw std::invalid_argument("The tools of the network do not follow this peer.");
    }

    return *found;
}

void PeerWatch::remove(const WatchedPeer& peer) noexcept {
    std::erase_if(peers, [&peer](const std::unique_ptr<WatchedPeer>& known) { return known.get() == &peer; });
}

} // namespace haylen::net
