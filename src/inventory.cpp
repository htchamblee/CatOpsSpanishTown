// inventory.cpp - what each tool does.
//
// Tool design notes:
//  * Cigarette  - the must-have. Sit, light up, three drags, smoke particles.
//                 Grants "COOL" (calmer adrenaline baseline, small stealth +
//                 attack bonus). Pure flavour otherwise. Smoking is bad for cats.
//  * Catnip     - 15 s rush: adrenaline spikes, +30% speed, +0.5 attack, but
//                 visibility x1.3 (you are NOT subtle on catnip).
//  * Toy mouse  - tossed along the camera direction; lowers adrenaline (play is
//                 calming). Walk over it to pick it back up. FUTURE(AI): distractor.
//  * Hairpin    - placeholder lock pick on house doors. FUTURE: lockpick minigame.
//  * Dirt/Soot/Ash - each use rolls in the next grime type; fur colour shifts for
//                 ~75 s, improving camo against matching surfaces.
//  * Scratching post - sharpen claws; banks +0.15 attack bonus (max +0.6) for
//                 the future combat system.
#include "inventory.h"
#include "effects.h"
#include "player.h"
#include "world.h"

#include <cstdio>

namespace catops {

Inventory::Inventory() {
    // Starting kit. ASSUMPTION: quantities chosen for a fun demo.
    slots_ = {
        {ToolId::Cigarette, "CIGARETTE", 5},
        {ToolId::Catnip, "CATNIP SACHET", 2},
        {ToolId::ToyMouse, "TOY MOUSE", 3},
        {ToolId::Hairpin, "HAIRPIN", -1},
        {ToolId::Grime, "DIRT/SOOT/ASH", 6},
        {ToolId::ScratchPost, "SCRATCHING POST", -1},
    };
    // FUTURE(COLLARS / LOOT): pickups in the world add new ToolIds here.
}

ToolSlot* Inventory::find(ToolId id) {
    for (ToolSlot& s : slots_)
        if (s.id == id) return &s;
    return nullptr;
}

int Inventory::count(ToolId id) const {
    for (const ToolSlot& s : slots_)
        if (s.id == id) return s.count;
    return 0;
}

void Inventory::add(ToolId id, int n) {
    if (ToolSlot* s = find(id))
        if (s->count >= 0) s->count += n;
}

bool Inventory::consume(ToolId id) {
    ToolSlot* s = find(id);
    if (!s) return false;
    if (s->count < 0) return true;
    if (s->count == 0) return false;
    --s->count;
    return true;
}

void Inventory::cycle(int dir) {
    int n = int(slots_.size());
    index_ = ((index_ + dir) % n + n) % n;
}

void Inventory::smoke(ToolContext& ctx) {
    if (count(ToolId::Cigarette) == 0) { ctx.say("Out of smokes. Maybe check under the porches."); return; }
    if (ctx.player.action == Action::Smoking) return;
    if (!ctx.player.canAct()) { ctx.say("Can't light up right now."); return; }
    consume(ToolId::Cigarette);
    ctx.player.startSmoking();
    static const char* lines[] = {"Lighting up. Death before domestication.", "Another day on 8th Street...",
                                  "A smoke on the sidewalk. Nobody owns this cat.", "Spanish Town nights hit different."};
    static int k = 0;
    ctx.say(lines[k++ % 4]);
}

void Inventory::useCurrent(ToolContext& ctx) {
    Player& p = ctx.player;
    switch (current().id) {
    case ToolId::Cigarette: smoke(ctx); break;

    case ToolId::Catnip:
        if (!consume(ToolId::Catnip)) { ctx.say("No catnip left."); break; }
        p.buffs.catnip = 15.0f;
        p.addAdrenaline(35.0f);
        ctx.say("CATNIP! Pupils the size of dinner plates. (+speed +attack -stealth)");
        break;

    case ToolId::ToyMouse: {
        if (!consume(ToolId::ToyMouse)) { ctx.say("No toy mice left. Go fetch the ones you threw."); break; }
        glm::vec3 f = ctx.camForward;
        f.y = 0.0f;
        f = glm::length(f) > 1e-4f ? glm::normalize(f) : glm::vec3(0, 0, 1);
        glm::vec3 from = p.pos + glm::vec3(0, 0.25f, 0) + f * 0.2f;
        ctx.effects.throwMouse(from, f * 5.5f + glm::vec3(0, 3.0f, 0) + glm::vec3(p.vel.x, 0, p.vel.z) * 0.5f);
        p.addAdrenaline(-12.0f);
        ctx.say("You bat the toy mouse across the yard. So calming. (walk over it to retrieve)");
        break;
    }

    case ToolId::Hairpin: {
        Door* d = ctx.world.nearestDoor(p.pos, 1.3f);
        if (!d) { ctx.say("Nothing to pick here. Find a front door (they're up on the porches)."); break; }
        if (d->unlocked) { ctx.say("Door " + d->label + " is already unlocked. Interiors coming soon."); break; }
        if (p.startPicking(d->pos)) {
            pickTarget_ = d->label;
            ctx.say("Working the lock on " + d->label + " with a hairpin...");
        }
        break;
    }

    case ToolId::Grime: {
        if (!p.canAct()) break;
        if (!consume(ToolId::Grime)) { ctx.say("Out of grime. (FUTURE: roll in real dirt patches)"); break; }
        Grime g = grimeCycle_ % 3 == 0 ? Grime::Dirt : (grimeCycle_ % 3 == 1 ? Grime::Soot : Grime::Ash);
        ++grimeCycle_;
        p.applyGrime(g);
        ctx.effects.dustBurst(p.pos, grimeColor(g));
        const char* tip = g == Grime::Dirt ? "Blends with fences, bark, dirt." :
                          g == Grime::Soot ? "Blends with asphalt, tires, deep shade." : "Blends with sidewalks, grey siding.";
        ctx.say(std::string("Rolled in ") + grimeName(g) + ". " + tip);
        break;
    }

    case ToolId::ScratchPost:
        if (scratchCooldown_ > 0.0f) { ctx.say("Claws still tingling. Give it a second."); break; }
        if (p.startScratching()) { scratchCooldown_ = 4.0f; ctx.say("Scritch scritch scritch..."); }
        break;

    default: break;
    }
}

void Inventory::update(float dt, ToolContext& ctx) {
    scratchCooldown_ = std::max(0.0f, scratchCooldown_ - dt);
    Player& p = ctx.player;
    if (p.evFinishedScratch) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "Claws sharpened. Stored attack bonus: +%.2f (combat TBD)", p.stats.storedAttackBonus);
        ctx.say(buf);
    }
    if (p.evFinishedPick) {
        if (Door* d = ctx.world.nearestDoor(p.pos, 1.5f)) d->unlocked = true;
        ctx.say("*click* " + pickTarget_ + " unlocked. [LOCKPICK MINIGAME + INTERIORS: FUTURE]");
    }
    if (p.evFinishedSmoke) ctx.say("Flicked the butt into the gutter. Feeling COOL.");
    int got = ctx.effects.collectMice(p.pos);
    if (got > 0) {
        add(ToolId::ToyMouse, got);
        ctx.say("Got the toy mouse back.");
    }
}

} // namespace catops
