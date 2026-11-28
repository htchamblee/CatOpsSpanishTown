// inventory.h - tools the cat carries. Q / mouse wheel cycles, E uses, F smokes.
#pragma once

#include <glm/glm.hpp>
#include <functional>
#include <string>
#include <vector>

namespace catops {

class Player;
class Effects;
class World;

enum class ToolId { Cigarette, Catnip, ToyMouse, Hairpin, Grime, ScratchPost, Count };

struct ToolSlot {
    ToolId id;
    const char* name;
    int count;          // -1 = unlimited / reusable
};

struct ToolContext {
    Player& player;
    Effects& effects;
    World& world;
    glm::vec3 camForward;
    std::function<void(const std::string&)> say;   // pushes a message to the overlay
};

class Inventory {
public:
    Inventory();

    void cycle(int dir);
    const ToolSlot& current() const { return slots_[size_t(index_)]; }
    const std::vector<ToolSlot>& slots() const { return slots_; }
    int index() const { return index_; }
    int count(ToolId id) const;
    void add(ToolId id, int n);
    bool consume(ToolId id);

    // Use the currently selected tool (E key).
    void useCurrent(ToolContext& ctx);
    // F key: light up regardless of the selected tool.
    void smoke(ToolContext& ctx);

    // Called each frame for cooldowns and for completing timed actions.
    void update(float dt, ToolContext& ctx);

private:
    ToolSlot* find(ToolId id);
    std::vector<ToolSlot> slots_;
    int index_ = 0;
    int grimeCycle_ = 0;
    float scratchCooldown_ = 0.0f;
    std::string pickTarget_;
};

} // namespace catops
