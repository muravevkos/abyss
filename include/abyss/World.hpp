#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>
#include <cmath>

namespace abyss {
// Scene-space positions are independent of the camera and rendering tiles.
// Double precision keeps large-world coordinates stable on the CPU.
struct WorldPosition { double x=0, y=0, z=0; };
struct WorldRotation { double x=0, y=0, z=0, w=1; };
struct WorldScale { double x=1, y=1, z=1; };
struct Transform {
    WorldPosition position{};
    WorldRotation rotation{};
    WorldScale scale{};
};
using EntityId=std::uint64_t;
struct WorldEntity {
    EntityId id=0;
    std::string name;
    Transform transform{};
    bool visible=true;
};
class World {
    std::vector<WorldEntity> entities_;
    EntityId nextId_=1;
public:
    EntityId create(std::string name, Transform transform={}) {
        const auto id=nextId_++;
        entities_.push_back({id,std::move(name),transform,true});
        return id;
    }
    WorldEntity* find(EntityId id) {
        for(auto& entity:entities_) if(entity.id==id) return &entity;
        return nullptr;
    }
    const WorldEntity* find(EntityId id) const {
        for(const auto& entity:entities_) if(entity.id==id) return &entity;
        return nullptr;
    }
    bool erase(EntityId id) {
        for(auto it=entities_.begin();it!=entities_.end();++it) {
            if(it->id==id) {entities_.erase(it);return true;}
        }
        return false;
    }
    const std::vector<WorldEntity>& entities() const { return entities_; }
};
}
