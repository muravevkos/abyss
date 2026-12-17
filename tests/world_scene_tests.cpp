#include "abyss/World.hpp"
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    abyss::World world;
    abyss::Transform transform{};
    transform.position={1250000.25, 42.5, -940000.75};
    const auto island=world.create("Island",transform);
    const auto vessel=world.create("Vessel");
    assert(island!=vessel);
    assert(world.entities().size()==2);
    assert(world.find(island));
    assert(world.find(island)->name=="Island");
    assert(std::abs(world.find(island)->transform.position.x-1250000.25)<1e-8);
    assert(world.find(vessel)->transform.scale.x==1.0);
    world.find(vessel)->transform.position={10.0,2.0,30.0};
    assert(world.find(vessel)->transform.position.z==30.0);
    assert(world.erase(island));
    assert(!world.find(island));
    assert(!world.erase(island));
    assert(world.entities().size()==1);
    std::cout<<"World entity lifecycle OK\n";
}
