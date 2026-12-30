// What a figure has noticed, and whether it fights: script functions 136 and 135. Behaviour module 0 of the original
// (Mac program 0x5d93d, 0x5d538, 0x5d304), rebuilt from what it does, no code taken over: every 10 ticks a figure looks
// for its opponents. It notices everybody nearer than character_stats_p + 64, whatever stands between them, and up to
// character_stats_p + 60 whoever is within + 144 degrees of its view and not behind a face of the room.
// Differences: the original looks from the head (node 4) and in the direction of the head, here it is a height above
// the feet and the direction of the body. Figures of one group (module 1) do not tell each other yet; no script that
// asks 136 uses it.
#include <algorithm>
#include <cmath>

#include "core/angles.h"
#include "game/combat.h"
#include "game/game_session.h"
#include "game/magic_items.h"

namespace silver::game {
namespace {

constexpr uint32_t kFar = 60, kNear = 64, kAngle = 144;
constexpr int kLookTicks = 10;
constexpr float kEyes = 0.9f;  // of the body height, own value for the head node

float length(const Vec3& v) {
    return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
}

}  // namespace

bool CombatSystem::sees(const Actor& a, const Actor& t) const {
    // The angle is never 0: such a figure comes from a savegame that did not have these values yet.
    const CharStats plain;
    const bool known = stat(a, kAngle) != 0;
    const float distance = length(t.position - a.position);
    if (distance < float(known ? stat(a, kNear) : plain.sight_near)) return true;
    if (distance >= float(known ? stat(a, kFar) : plain.sight_far)) return false;
    const Vec3 eyes = a.position + Vec3{0, body_height_of(a.handle) * kEyes, 0};
    const Vec3 head = t.position + Vec3{0, body_height_of(t.handle) * kEyes, 0};
    const Vec3 to = head - eyes;
    const float yaw = a.yaw * kPi / 180.0f;
    const float cosine = (to.x * std::sin(yaw) + to.z * std::cos(yaw)) / std::max(length(to), 1.0f);
    const float angle = std::acos(std::clamp(cosine, -1.0f, 1.0f)) * 180.0f / kPi;
    return angle < float(known ? stat(a, kAngle) : plain.sight_angle) && !s_->first_face(eyes, head).hit;
}

void CombatSystem::look_around(Fighter& f, const Actor& a) {
    if (!f.ai || f.halted) {
        f.noticed = false;  // module 0 is off
        return;
    }
    if (s_->enemies_paused() || (s_->tick_ + a.handle / 16) % kLookTicks != 0) return;
    // Foes look for the heroes, all others for the foes (0x5d656).
    const Side wanted = side(a.handle) == Side::Foe ? Side::Hero : Side::Foe;
    f.noticed = std::any_of(fighters_.begin(), fighters_.end(), [&](const auto& kv) {
        const Actor* t = actor(kv.first);
        return t && t != &a && !t->dead && !t->gone && side(kv.first) == wanted && !s_->hidden(kv.first) &&
               !lying(kv.first) && !magic_items::unseen(*s_, kv.first) && sees(a, *t);
    });
}

bool CombatSystem::has_noticed(int32_t handle) const {
    const Fighter* f = fighter(handle);
    const Actor* a = actor(handle);
    return f && a && !a->dead && f->noticed;
}

bool CombatSystem::in_fight(int32_t handle) const {
    const Fighter* f = fighter(handle);
    const Actor* a = actor(handle);
    if (!f || !a || a->dead || (!f->forced && !f->turn)) return false;
    const Actor* t = actor(f->forced ? f->forced : f->target);
    return t && !t->dead && !t->gone;
}

}  // namespace silver::game
