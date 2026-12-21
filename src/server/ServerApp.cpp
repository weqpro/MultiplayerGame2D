#include "server/ServerApp.h"

#include <cstddef>
#include <iostream>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <raylib.h>

#include "server/controllers/NetworkController.h"
#include "shared/Messages.h"
#include "shared/Protocol.h"
#include "shared/Renderer.h"
#include "shared/controllers/KeyboardController.h"
#include "shared/entities/NPC.h"
#include "shared/entities/Player.h"
#include "shared/types/Appearance.h"
#include "server/controllers/ZombieController.h"

namespace server {
namespace {

constexpr uint32_t SHUTDOWN_DRAN_STEPS_MS = 50;

constexpr int SHUTDOWN_DRAIN_STEPS = 20;

constexpr std::size_t NPC_COUNT = 5;
constexpr std::size_t NPC_LEASH = 120.0f;

shared::SpriteKind randomPlayerSprite() {
    constexpr int first = static_cast<int>(shared::SpriteKind::BARBARIAN);
    constexpr int last = static_cast<int>(shared::SpriteKind::ROGUE);
    return static_cast<shared::SpriteKind>(GetRandomValue(first, last));
}

Vector2 randomPoint(int minX, int maxX, int minY, int maxY) {
    return {static_cast<float>(GetRandomValue(minX, maxX)), static_cast<float>(GetRandomValue(minY, maxY))};
}
constexpr float TILE = static_cast<float>(shared::Renderer::TILE);

constexpr int SPAWN_ATTEMPTS = 100;

std::optional<Vector2> randomFloorPoint(const shared::WorldMap& map) {
    const int maxX = static_cast<int>(static_cast<float>(map.width()) * TILE) - 1;
    const int maxY = static_cast<int>(static_cast<float>(map.height()) * TILE) - 1;
    for (int i = 0; i < SPAWN_ATTEMPTS; ++i) {
        const Vector2 p = randomPoint(0, maxX, 0, maxY);
        if (!map.solid(static_cast<int>(p.x / TILE), static_cast<int>(p.y / TILE))) {
            return p;
        }
    }
    return std::nullopt;
}

} // namespace

ServerApp::ServerApp(uint16_t port, size_t peerCount)
    : Base(port, peerCount),
      port_(port),
      peerCount_(peerCount) {}

bool ServerApp::onStartUp() {
    std::cout << "Server listening on port " << port_
              << " (up to " << peerCount_ << " peers).\n";

    renderer_.loadAtlas();

    try {
        renderer_.loadSprites("assets/animations.json");
    } catch (...) {
        std::cerr << "Failed to load sprites" << std::endl;
    }

    if (!match_.start(world_)) {
        return false;
    }
    return true;
}

void ServerApp::beginMatch() {
    match_.begin();
    spawnAmbientZombies();
}

void ServerApp::spawnAmbientZombies() {
    const auto& map = world_.worldMap();
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dist(0, 1);
    for (int i = 0; i < NPC_COUNT; ++i) {
        const auto spot = randomFloorPoint(map);
        if (!spot) {
            continue;
        }
        const Vector2 home = *spot;
        int bit = dist(gen);
        std::optional<shared::SpriteKind> sprite;
        if (bit == 0) {
            sprite = shared::parseSpriteKind("zombieMichael");
        } else {
            sprite = shared::parseSpriteKind("walkyZombie");
        }
        auto& npc = world_.spawn<shared::NPC>(shared::Body{.pos = home},
                                              shared::Appearance{.color = GRAY, .size = {12.0f, 12.0f}, .sprite = sprite.has_value() ? sprite.value() : shared::SpriteKind::NONE});
        world_.possess<ZombieController>(npc, home, NPC_LEASH, 120.0f);
    }
}

bool ServerApp::restartMatch() {
    context_.broadcast(shared::MatchResetMessage{});
    world_.reset();
    activeAttacks_.clear();
    frozen_ = false;
    if (!match_.start(world_)) {
        return false;
    }

    auto sessions = std::exchange(sessions_, {});
    for (auto& [peer, session] : sessions) {
        replicator_.leave(peer);
        spawnClient(peer, std::move(session.name), session.sprite);
    }
    return true;
}

bool ServerApp::startGame(const std::string& hostName) {
    const auto& map = world_.worldMap();
    hostName_ = hostName;
    hostSprite_ = randomPlayerSprite();
    auto& [cam, camCtrl] = world_.camera();
    camCtrl.bounds = {0, 0, static_cast<float>(map.width()) * TILE, static_cast<float>(map.height()) * TILE};
    if (match_.acceptsNewPlayers()) {
        spawnHost();
    } else {
        hostPawn_ = shared::NULL_ENTITY;
        if (match_.playerZone()) camCtrl.snapTo(cam, tileCenter(match_.playerZone()->center()));
    }
    inGame_ = true;
    return true;
}

void ServerApp::spawnHost() {
    auto& host = match_.spawnPlayer(world_, hostName_, hostSprite_);
    auto& [cam, camCtrl] = world_.camera();
    camCtrl.snapTo(cam, host.body().pos);
    world_.possess<shared::KeyboardController>(host);
    hostPawn_ = host.id();
}

void ServerApp::respawnDeadPlayers() {
    for (auto& [peer, session] : sessions_) {
        if (world_.entities().find(session.pawn)) continue;
        session.pawn = spawnPawn(session);
        context_.send(peer, shared::PossessMessage{.pawn = session.pawn});
    }
    if (inGame_ && !world_.entities().find(hostPawn_)) {
        spawnHost();
    }
}

void ServerApp::onShutDown() {
    ENetHost* host = context_.getHost();
    if (!host) {
        return;
    }

    std::cout << "Shutting down, disconnecting " << connectedPeers_ << " peer(s).\n";

    for (ENetPeer* peer = host->peers; peer < host->peers + host->peerCount; ++peer) {
        if (peer->state == ENET_PEER_STATE_CONNECTED) {
            enet_peer_disconnect(peer, 0);
        }
    }

    for (int i = 0; i < SHUTDOWN_DRAIN_STEPS && connectedPeers_ > 0; ++i) {
        service(SHUTDOWN_DRAN_STEPS_MS);
    }

    for (ENetPeer* peer = host->peers; peer < host->peers + host->peerCount; ++peer) {
        if (peer->state != ENET_PEER_STATE_DISCONNECTED) {
            enet_peer_reset(peer);
        }
    }
    connectedPeers_ = 0;
}

void ServerApp::onConnect(ENetPeer* peer) {
    ++connectedPeers_;
    std::cout << "New peer connected" << std::endl;
}

void ServerApp::onReceive(ENetPeer* peer, ENetPacket* packet, uint8_t /*channelID*/) {
    const std::span<const std::byte> data(reinterpret_cast<const std::byte*>(packet->data), packet->dataLength);
    const auto result = shared::dispatch<shared::ClientMessages>(data, [this, peer](const auto& message) {
        handle(peer, message);
    });
    if (result != shared::DispatchResult::OK) {
        //TODO: handle
        std::cout << "Bad packet (" << static_cast<int>(result) << ")" << std::endl;
    }
}

void ServerApp::handle(ENetPeer* peer, const shared::ControlsMessage& message) {
    if (auto* controller = networkControllerOf(peer)) {
        controller->submit(message.seq, message.controls);
    }
}

void ServerApp::handle(ENetPeer* peer, const shared::JoinMessage& message) {
    if (sessions_.contains(peer)) return;

    std::string name(message.name.begin(), message.name.end());
    std::erase_if(name, [](unsigned char c) { return c < 32 || c > 125; });
    if (name.size() > 16) name.resize(16);
    if (name.empty()) name = "player";

    spawnClient(peer, std::move(name), randomPlayerSprite());
}

void ServerApp::spawnClient(ENetPeer* peer, std::string name, shared::SpriteKind sprite) {
    Session& session = sessions_[peer] = Session{shared::NULL_ENTITY, std::move(name), sprite};
    if (match_.acceptsNewPlayers()) {
        session.pawn = spawnPawn(session);
    }
    replicator_.join(peer, session.pawn);
    context_.send(peer, match_.status());
}

shared::EntityId ServerApp::spawnPawn(const Session& session) {
    auto& pawn = match_.spawnPlayer(world_, session.name, session.sprite);
    world_.possess<NetworkController>(pawn);
    return pawn.id();
}

void ServerApp::enqueueAction(ENetPeer* peer, const shared::Action& action) {
    if (auto* controller = networkControllerOf(peer)) {
        controller->enqueue(action);
    }
}

NetworkController* ServerApp::networkControllerOf(ENetPeer* peer) {
    const auto session = sessions_.find(peer);
    if (session == sessions_.end()) {
        return nullptr;
    }
    return world_.controllerOf<NetworkController>(session->second.pawn);
}

void ServerApp::onDisconnect(ENetPeer* peer) {
    if (connectedPeers_ > 0) {
        --connectedPeers_;
    }
    std::cout << "Peer disconnected from " << peer->address.host << ":" << peer->address.port
              << " (" << connectedPeers_ << " remaining).\n";

    replicator_.leave(peer);
    const auto session = sessions_.find(peer);
    if (session == sessions_.end()) {
        return;
    }
    world_.despawn(session->second.pawn);
    sessions_.erase(session);
}

void ServerApp::onTick(uint64_t tick) {
    if (WindowShouldClose()) {
        stop();
    }
    if (!frozen_) {
        world_.update(tickSeconds());
        match_.update(world_, tickSeconds());
        if (match_.takeWaveCleared()) {
            respawnDeadPlayers();
        }
        if (everyoneDead()) {
            match_.lose(shared::GameOver::ALL_PLAYERS_DEAD);
        }
        frozen_ = match_.phase() == shared::MatchPhase::OVER;
    }
    if (match_.takeStatusChanged()) {
        context_.broadcast(match_.status());
    }

    auto attacks = world_.pendingActiveAttacks();
    activeAttacks_.insert(activeAttacks_.end(), attacks.begin(), attacks.end());

    replicator_.flush(world_, tick);

    for (auto& a : activeAttacks_) a.timeLeft -= tickSeconds();
    std::erase_if(activeAttacks_, [](const shared::ActiveAttack& a) { return a.timeLeft <= 0.0f; });

    if (!inGame_) {
        BeginDrawing();
        const auto action = menu_.frame();
        EndDrawing();
        if (action == shared::MainMenu::Result::Quit) {
            stop();
        } else if (action == shared::MainMenu::Result::Start) {
            const bool ready = match_.phase() != shared::MatchPhase::OVER || restartMatch();
            if (!ready || !startGame(menu_.username())) {
                stop();
            }
        }
        return;
    }
    auto& [cam, camCtrl] = world_.camera();
    const auto& entities = world_.entities();
    const auto* me = entities.find<shared::Player>(hostPawn_);
    const auto* followed = me ? me : spectator_.follow(entities, hostPawn_, cam.target);
    if (followed) {
        camCtrl.update(cam, tickSeconds(), followed->body().pos, followed->body().pos - followed->prevPos());
    }
    const auto status = match_.status();
    const bool gameOver = status.phase == shared::MatchPhase::OVER;

    BeginDrawing();
    ClearBackground(RAYWHITE);
    const bool leave = renderer_.render(entities, world_.worldMap(), cam, status, hostPawn_, activeAttacks_);
#ifdef ENABLE_DEBUG_DRAW
    if (IsKeyPressed(KEY_Y)) showFlowField_ = !showFlowField_;
    if (IsKeyPressed(KEY_U)) showSpawnZones_ = !showSpawnZones_;
    constexpr int T = shared::Renderer::TILE;
    if (showSpawnZones_) {
        BeginMode2D(cam);
        auto drawZone = [](const SpawnZone& zone, Color color) {
            for (const Tile& t : zone.candidates()) {
                DrawRectangleLinesEx({t.x * T + 1.0f, t.y * T + 1.0f, T - 2.0f, T - 2.0f}, 2.0f, color);
            }
        };
        if (match_.playerZone()) drawZone(*match_.playerZone(), GREEN);
        if (match_.waves()) {
            for (const SpawnZone& zone : match_.waves()->spawnerZones()) drawZone(zone, RED);
        }
        EndMode2D();
    }
    if (showFlowField_) {
        BeginMode2D(cam);
        if (me) DrawCircleLinesV(me->body().pos, 120.0f, WHITE);
        {
            Vector2 tl = GetScreenToWorld2D({0, 0}, cam);
            Vector2 br = GetScreenToWorld2D({float(GetScreenWidth()), float(GetScreenHeight())}, cam);
            int ox0 = std::max(0, int(tl.x) / T);
            int oy0 = std::max(0, int(tl.y) / T);
            int ox1 = std::min(int(world_.worldMap().width()) - 1, int(br.x) / T);
            int oy1 = std::min(int(world_.worldMap().height()) - 1, int(br.y) / T);
            const auto& occ = world_.occupancy();
            for (int y = oy0; y <= oy1; ++y) {
                for (int x = ox0; x <= ox1; ++x) {
                    uint8_t n = occ.count(x, y);
                    if (n == 0) continue;
                    unsigned char alpha = static_cast<unsigned char>(std::min(180, int(n) * 45));
                    DrawRectangle(x * T, y * T, T, T, {230, 41, 55, alpha});
                }
            }
        }
        const auto* field = world_.flowFields().fieldFor(hostPawn_);
        if (field) {
            constexpr int STEP = T / 2;
            constexpr float Tf = float(T);
            Vector2 tl = GetScreenToWorld2D({0, 0}, cam);
            Vector2 br = GetScreenToWorld2D({float(GetScreenWidth()), float(GetScreenHeight())}, cam);
            int px0 = std::max(0, int(tl.x) / STEP * STEP);
            int py0 = std::max(0, int(tl.y) / STEP * STEP);
            int px1 = std::min(int(world_.worldMap().width()) * T, int(br.x) + STEP);
            int py1 = std::min(int(world_.worldMap().height()) * T, int(br.y) + STEP);

            float maxCost = 0.0f;
            int tx0 = std::max(0, px0 / T);
            int ty0 = std::max(0, py0 / T);
            int tx1 = std::min(int(world_.worldMap().width()) - 1, px1 / T);
            int ty1 = std::min(int(world_.worldMap().height()) - 1, py1 / T);
            for (int ty = ty0; ty <= ty1; ++ty)
                for (int tx = tx0; tx <= tx1; ++tx) {
                    float c = field->cost(tx, ty);
                    if (c < 1e30f && c > maxCost) maxCost = c;
                }
            if (maxCost < 1.0f) maxCost = 1.0f;

            for (int py = py0; py < py1; py += STEP) {
                for (int px = px0; px < px1; px += STEP) {
                    float spx = float(px) + STEP / 2.0f;
                    float spy = float(py) + STEP / 2.0f;

                    float sx = spx / Tf - 0.5f;
                    float sy = spy / Tf - 0.5f;
                    int ix = int(std::floor(sx));
                    int iy = int(std::floor(sy));
                    float fx = sx - float(ix);
                    float fy = sy - float(iy);

                    Vector2 d00 = field->direction(ix, iy);
                    Vector2 d10 = field->direction(ix + 1, iy);
                    Vector2 d01 = field->direction(ix, iy + 1);
                    Vector2 d11 = field->direction(ix + 1, iy + 1);

                    Vector2 dir = {
                        d00.x * (1-fx)*(1-fy) + d10.x * fx*(1-fy) + d01.x * (1-fx)*fy + d11.x * fx*fy,
                        d00.y * (1-fx)*(1-fy) + d10.y * fx*(1-fy) + d01.y * (1-fx)*fy + d11.y * fx*fy,
                    };
                    float dlen = std::sqrt(dir.x*dir.x + dir.y*dir.y);
                    if (dlen < 1e-6f) continue;
                    dir.x /= dlen;
                    dir.y /= dlen;

                    float t = std::clamp(field->cost(px / T, py / T) / maxCost, 0.0f, 1.0f);
                    unsigned char cr, cg, cb;
                    if (t < 0.5f) {
                        float s = t * 2.0f;
                        cr = (unsigned char)(s * 255);
                        cg = (unsigned char)(200 + s * (165 - 200));
                        cb = 0;
                    } else {
                        float s = (t - 0.5f) * 2.0f;
                        cr = (unsigned char)(255 + s * (230 - 255));
                        cg = (unsigned char)(165 + s * (41 - 165));
                        cb = (unsigned char)(s * 55);
                    }
                    Color color = {cr, cg, cb, 180};

                    float len = STEP * 0.35f;
                    float ex = spx + dir.x * len;
                    float ey = spy + dir.y * len;
                    DrawLineEx({spx, spy}, {ex, ey}, 1.0f, color);

                    float nx = -dir.y, ny = dir.x;
                    float wl = STEP * 0.15f;
                    float bx = ex - dir.x * wl;
                    float by = ey - dir.y * wl;
                    DrawLineEx({ex, ey}, {bx + nx * wl, by + ny * wl}, 1.0f, color);
                    DrawLineEx({ex, ey}, {bx - nx * wl, by - ny * wl}, 1.0f, color);
                }
            }
        }
        EndMode2D();
    }
#endif
    if (!me && followed && !gameOver) {
        spectator_.step(entities, hostPawn_, renderer_.drawSpectating(followed->username(), hostPawn_ == shared::NULL_ENTITY));
    }
    if (status.phase == shared::MatchPhase::WAITING && renderer_.drawPlayButton()) {
        beginMatch();
    }
    const bool toMenu = gameOver && renderer_.drawGameOver(status);
    EndDrawing();
    if (leave || toMenu) leaveToMenu();
}

bool ServerApp::everyoneDead() const {
    const auto alive = [this](shared::EntityId pawn) { return world_.entities().find(pawn) != nullptr; };
    bool anyone = inGame_;
    if (inGame_ && alive(hostPawn_)) return false;
    for (const auto& [peer, session] : sessions_) {
        anyone = true;
        if (alive(session.pawn)) return false;
    }
    return anyone;
}

void ServerApp::leaveToMenu() {
    if (world_.entities().find(hostPawn_)) {
        world_.despawn(hostPawn_);
    }
    hostPawn_ = shared::NULL_ENTITY;
    inGame_ = false;
    spectator_.reset();
    while (GetCharPressed() > 0) {}
    if (match_.phase() == shared::MatchPhase::OVER) {
        menu_.setStatus("Game over. Press Start to create a new game.");
    } else {
        menu_.setStatus("You left the game. The server is still running.");
    }
}
} // namespace server
