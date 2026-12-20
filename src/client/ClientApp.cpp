#include "client/ClientApp.h"

#include <charconv>
#include <cstddef>
#include <enet/enet.h>
#include <iostream>
#include <span>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

#include "shared/Messages.h"
#include "shared/Protocol.h"
#include "shared/entities/Player.h"
#include "shared/types/Ids.h"

namespace client {
namespace {

constexpr uint32_t SHUTDOWN_DRAIN_MS = 50;

constexpr int SHUTDOWN_DRAIN_STEPS = 20;

std::pair<std::string, uint16_t> parseAddress(const std::string& text, uint16_t defaultPort) {
    const auto colon = text.rfind(':');
    if (colon == std::string::npos) {
        return {text, defaultPort};
    }
    int port = 0;
    const char* first = text.data() + colon + 1;
    const char* last = text.data() + text.size();
    const auto [end, ec] = std::from_chars(first, last, port);
    if (ec != std::errc{} || end != last || port <= 0 || port > 65535) {
        return {text, defaultPort};
    }
    return {text.substr(0, colon), static_cast<uint16_t>(port)};
}

} // namespace

ClientApp::ClientApp(uint16_t port, size_t peerCount)
    : ClientApp("127.0.0.1", port, peerCount) {
}

ClientApp::ClientApp(std::string hostName, uint16_t port, size_t peerCount)
    : Base(peerCount),
      hostName_(std::move(hostName)),
      port_(port) {
}

bool ClientApp::onStartUp() {
    renderer_.loadAtlas();
    renderer_.loadSprites("assets/animations.json");

    menu_.setAddress(hostName_);
    return true;
}

void ClientApp::beginConnect() {
    auto [host, port] = parseAddress(menu_.address(), port_);
    hostName_ = std::move(host);
    port_ = port;

    std::cout << "Initiating connection to " << hostName_ << ":" << port_ << "...\n";

    peer_ = context_.connect(hostName_, port_);
    if (!peer_) {
        menu_.setStatus("Could not start the connection", true);
        return;
    }
    menu_.setStatus("Connecting to " + hostName_ + ":" + std::to_string(port_) + "...");
}

void ClientApp::drawMenu() {
    menu_.setBusy(peer_ != nullptr);

    BeginDrawing();
    const auto action = menu_.frame();
    EndDrawing();

    if (action == shared::MainMenu::Result::Quit) {
        stop();
    } else if (action == shared::MainMenu::Result::Start) {
        beginConnect();
    }
}

void ClientApp::onTick(uint64_t /*tick*/) {
    if (WindowShouldClose()) {
        stop();
    }
    if (peer_ && peer_->state == ENET_PEER_STATE_CONNECTED && !world_.gameOver()) {
        if (const auto sample = world_.sampleIntent(tickSeconds())) {
            const auto& [seq, intent] = *sample;
            context_.send(peer_, shared::ControlsMessage{.seq = seq, .controls = intent.controls});
            for (const shared::Action& action : intent.actions) {
                std::visit([this](const auto& a) {
                    context_.send(peer_, shared::ActionMessage<std::remove_cvref_t<decltype(a)>>{a});
                }, action);
            }
        }
    }

    if (!mapReady_) {
        drawMenu();
        return;
    }

    auto& [cam, camCtrl] = world_.camera();
    world_.tickVisuals(tickSeconds());
    const int pingMs = (peer_ && peer_->state == ENET_PEER_STATE_CONNECTED)
                       ? static_cast<int>(peer_->roundTripTime) : -1;
    const auto& entities = world_.entities();
    const auto* me = entities.find<shared::Player>(world_.pawn());
    const auto* followed = me ? me : spectator_.follow(entities, world_.pawn(), cam.target);
    if (!boundReady_) {
        auto& map = world_.worldMap();
        constexpr float TILE = 16.0f;
        camCtrl.bounds = {0, 0, static_cast<float>(map.width()) * TILE, static_cast<float>(map.height()) * TILE};
        if (followed) camCtrl.snapTo(cam, followed->body().pos);
        boundReady_ = true;
    }
    if (followed) {
        camCtrl.update(cam, tickSeconds(), followed->body().pos, followed->body().pos - followed->prevPos());
    }

    BeginDrawing();
    ClearBackground(RAYWHITE);
    const bool leave = renderer_.render(entities, world_.worldMap(), cam, world_.matchStatus(), world_.pawn(),
                                        world_.activeAttacks(), pingMs);
    if (!me && followed && !world_.gameOver()) {
        spectator_.step(entities, world_.pawn(), renderer_.drawSpectating(followed->username(), world_.pawn() == shared::NULL_ENTITY));
    }
    if (world_.waitingForHost()) {
        renderer_.drawWaitingForHost();
    }
    const bool toMenu = world_.gameOver() && renderer_.drawGameOver(world_.matchStatus());
    EndDrawing();
    if (leave || toMenu) leaveToMenu();
}

void ClientApp::leaveToMenu() {
    leaving_ = true;

    if (peer_ && peer_->state == ENET_PEER_STATE_CONNECTED) {
        enet_peer_disconnect(peer_, 0);
        for (int i = 0; i < SHUTDOWN_DRAIN_STEPS && peer_; ++i) {
            service(SHUTDOWN_DRAIN_MS);
        }
    }
    if (peer_) {
        enet_peer_reset(peer_);
        peer_ = nullptr;
    }
    leaving_ = false;

    world_.reset();
    spectator_.reset();
    mapReady_ = false;
    boundReady_ = false;
    while (GetCharPressed() > 0) {}
    menu_.setStatus("You left the game.");
}
void ClientApp::onShutDown() {
    if (peer_ && peer_->state == ENET_PEER_STATE_CONNECTED) {
        enet_peer_disconnect(peer_, 0);

        for (int i = 0; i < SHUTDOWN_DRAIN_STEPS && peer_; ++i) {
            service(SHUTDOWN_DRAIN_MS);
        }

        if (peer_) {
            enet_peer_reset(peer_);
        }
    }
    peer_ = nullptr;
}

void ClientApp::onConnect(ENetPeer* /*peer*/) {
    std::cout << "Connected to server.\n";
    const std::string& n = menu_.username();
    context_.send(peer_, shared::JoinMessage{.name = std::vector<char>(n.begin(), n.end())});
}

void ClientApp::onReceive(ENetPeer* /*peer*/, ENetPacket* packet, uint8_t /*channelID*/) {
    const std::span<const std::byte> data(reinterpret_cast<const std::byte*>(packet->data), packet->dataLength);
    const auto result = shared::dispatch<shared::ServerMessages>(data, [this](const auto& message) {
        world_.apply(message);
        using M = std::remove_cvref_t<decltype(message)>;
        if constexpr (std::is_same_v<M, shared::MapMessage>) {
            mapReady_ = true;
        } else if constexpr (std::is_same_v<M, shared::MatchResetMessage>) {
            spectator_.reset();
            mapReady_ = false;
            boundReady_ = false;
        }
    });
    if (result != shared::DispatchResult::OK) {
        //TODO: handle
        std::cout << "Bad packet (" << static_cast<int>(result) << ")" << std::endl;
    }
}

void ClientApp::onDisconnect(ENetPeer* /*peer*/) {
    peer_ = nullptr;
    if (leaving_) return;

    if (!mapReady_) {
        std::cout << "Connection to " << hostName_ << ":" << port_ << " failed.\n";
        menu_.setStatus("Could not connect to " + hostName_ + ":" + std::to_string(port_), true);
        return;
    }

    std::cout << "Server disconnected. Terminating game loop.\n";
    stop();
}

} // namespace client
