#include "server/controllers/ZombieController.h"

#include <optional>
#include <ranges>
#include <algorithm>
#include <vector>

#include <raymath.h>

#include "server/controllers/WanderController.h"
#include "server/FlowFieldManager.h"
#include "shared/entities/Agent.h"
#include "shared/entities/Entity.h"
#include "shared/entities/EntityRegistry.h"
#include "shared/entities/Player.h"

namespace server {

shared::Intent ZombieController::decide(const shared::WorldView& ctx) {
    const Vector2 selfPos = ctx.self.body().pos;

    const shared::Entity* target = targetId_ ? ctx.world.find(*targetId_) : nullptr;
    if (target && Vector2DistanceSqr(target->body().pos, selfPos) > playerDistanceSqr_) {
        target = nullptr;
    }
    if (!target) {
        targetId_ = tryFindPlayer(ctx);
        target = targetId_ ? ctx.world.find(*targetId_) : nullptr;
    }
    if (!target && goal_ != shared::NULL_ENTITY) {
        target = ctx.world.find(goal_);
    }
    if (!target) {
        return WanderController::decide(ctx);
    }
    return moveAndAttack(ctx, *target);
}

shared::Intent ZombieController::moveAndAttack(const shared::WorldView& ctx, const shared::Entity& target) const {
    const Vector2 selfPos = ctx.self.body().pos;

    Vector2 dir = {0, 0};
    if (ctx.flowFields) {
        dir = ctx.flowFields->getDirection(target.id(), selfPos);
    }
    if (dir.x == 0.0f && dir.y == 0.0f) {
        dir = Vector2Normalize(Vector2Subtract(target.body().pos, selfPos));
    }

    shared::Intent intent{.controls = {.move = dir}};
    if (ctx.self.canAttack() && ctx.self.inReach(target)) {
        const Vector2 toTarget = Vector2Normalize(Vector2Subtract(target.body().pos, selfPos));
        intent.actions.push_back(shared::MeleeAction{.dir = toTarget});
    }
    return intent;
}

std::optional<shared::EntityId> ZombieController::tryFindPlayer(const shared::WorldView& ctx) {
    const Vector2 selfPos = ctx.self.body().pos;

    auto nearby = ctx.world.all<shared::Player>()
                | std::views::transform([selfPos](const shared::Player& p) {
                    return std::pair{Vector2DistanceSqr(p.body().pos, selfPos), &p};
                })
                | std::views::filter([this](const auto& e) { return e.first <= playerDistanceSqr_; })
                | std::ranges::to<std::vector>();

    std::ranges::sort(nearby, {}, &decltype(nearby)::value_type::first);

    if (nearby.empty()) return std::nullopt;
    return nearby.front().second->id();
}

}
